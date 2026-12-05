#pragma once
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#import <dispatch/dispatch.h>

// Process-wide bookkeeping for the actual CFRetain owners, including uncached
// VRAM roots. Neither registry owns a texture, surface, device or keep dictionary.
// This retains the existing CFGetRetainCount heuristic: framework/transient
// retains can delay collection; the count is not a formal external-lifetime API.
static char nvmtl_surface_keep_key;
static NSMutableDictionary<NSValue *, NSHashTable<NVMTLTexture *> *> *nvmtl_surface_owners;
static NSHashTable<NSMutableDictionary *> *nvmtl_surface_keeps;

static NSObject *nvmtl_surface_owner_monitor(void) {
    static NSObject *monitor;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ monitor = [NSObject new]; });
    return monitor;
}

static NSHashTable *nvmtl_surface_owner_weak_identity_set(void) {
    // Mutable dictionaries compare/hash by contents, so default object equality
    // would merge different devices' empty keeps and break after mutation.
    return [NSHashTable hashTableWithOptions:NSPointerFunctionsWeakMemory |
                                            NSPointerFunctionsObjectPointerPersonality];
}

static void nvmtl_surface_owner_register(NVMTLTexture *root) {
    if (!root || root->_parent || !root->_surfOwned || !root->_surf) return;
    @autoreleasepool {
        @synchronized (nvmtl_surface_owner_monitor()) {
            if (!nvmtl_surface_owners) nvmtl_surface_owners = [NSMutableDictionary new];
            NSValue *key = [NSValue valueWithPointer:root->_surf];
            NSHashTable *owners = nvmtl_surface_owners[key];
            if (!owners) nvmtl_surface_owners[key] = owners = nvmtl_surface_owner_weak_identity_set();
            [owners addObject:root];
        }
    }
}

static void nvmtl_surface_owner_unregister(__unsafe_unretained NVMTLTexture *root) {
    if (!root || !root->_surf) return;
    @autoreleasepool {
        @synchronized (nvmtl_surface_owner_monitor()) {
            NSValue *key = [NSValue valueWithPointer:root->_surf];
            NSHashTable *owners = nvmtl_surface_owners[key];
            [owners removeObject:root];
            if (!owners.count) [nvmtl_surface_owners removeObjectForKey:key];
            if (!nvmtl_surface_owners.count) nvmtl_surface_owners = nil;
            if (!nvmtl_surface_keeps.count) nvmtl_surface_keeps = nil;
        }
    }
}

// Caller holds the one process-wide monitor. Hold every weakly loaded owner and
// keep until after unlock: deleting keep entries must never be the final release
// under this monitor. Active views/command buffers retain their roots normally.
static void nvmtl_surface_owner_collect_locked(NSMutableArray *releaseAfterUnlock) {
    NSArray *keeps = nvmtl_surface_keeps.allObjects ?: @[];
    [releaseAfterUnlock addObjectsFromArray:keeps];
    NSMutableDictionary<NSValue *, NSArray<NVMTLTexture *> *> *snapshots = [NSMutableDictionary new];
    for (NSValue *key in nvmtl_surface_owners.allKeys) {
        NSArray<NVMTLTexture *> *owners = nvmtl_surface_owners[key].allObjects ?: @[];
        [releaseAfterUnlock addObjectsFromArray:owners];
        if (!owners.count) {
            [nvmtl_surface_owners removeObjectForKey:key];
            continue;
        }
        snapshots[key] = owners;
    }
    // Load all weak owners before any keep mutation so every counted surface
    // retain stays stable throughout this collection pass.
    NSMutableSet<NSValue *> *collectable = [NSMutableSet new];
    for (NSValue *key in snapshots) {
        NSArray<NVMTLTexture *> *owners = snapshots[key];
        IOSurfaceRef surface = (IOSurfaceRef)key.pointerValue;
        NSUInteger internalOwners = 0;
        for (NVMTLTexture *root in owners)
            if (!root->_parent && root->_surfOwned && root->_surf == surface) ++internalOwners;
        if (!internalOwners || CFGetRetainCount(surface) > (CFIndex)internalOwners) continue;
        // Count distinct owner objects, never dictionary keys. Remove every
        // descriptor/plane/device keep for this exact pointer without merging
        // incompatible images or explicitly destroying any live resource.
        [collectable addObject:key];
    }
    for (NSMutableDictionary *keep in keeps) {
        for (id cacheKey in keep.allKeys) {
            NVMTLTexture *root = keep[cacheKey];
            if (root && [collectable containsObject:[NSValue valueWithPointer:root->_surf]]) {
                [releaseAfterUnlock addObject:root];
                [keep removeObjectForKey:cacheKey];
            }
        }
    }
    if (!nvmtl_surface_owners.count) nvmtl_surface_owners = nil;
    // Rebuild the weak set to discard dead slots; empty keeps can re-register
    // on their next insertion. No per-surface empty bucket remains indefinitely.
    NSHashTable *liveKeeps = nvmtl_surface_owner_weak_identity_set();
    for (NSMutableDictionary *keep in keeps) if (keep.count) [liveKeeps addObject:keep];
    nvmtl_surface_keeps = liveKeeps.count ? liveKeeps : nil;
}

static void nvmtl_surface_owner_collect(void) {
    // Foundation weak loads/allObjects may autorelease temporary strong owners.
    // Drain those snapshots here, after unlock, rather than inheriting a long
    // caller autorelease pool and delaying the backing's actual retirement.
    @autoreleasepool {
        __attribute__((objc_precise_lifetime)) NSMutableArray *releaseAfterUnlock = [NSMutableArray new];
        @synchronized (nvmtl_surface_owner_monitor()) {
            nvmtl_surface_owner_collect_locked(releaseAfterUnlock);
        }
        [releaseAfterUnlock removeAllObjects];
    }
}

// All explicit keep creation/insertion/removal uses the process-wide monitor.
// The surrounding device lock continues to protect that device's weak cache.
static void nvmtl_surface_keep(id dev, NSString *key, NVMTLTexture *root) {
    if (!dev || !key || !root) return;
    @autoreleasepool {
        __attribute__((objc_precise_lifetime)) NSMutableArray *releaseAfterUnlock = [NSMutableArray new];
        @synchronized (nvmtl_surface_owner_monitor()) {
            NSMutableDictionary *keep = objc_getAssociatedObject(dev, &nvmtl_surface_keep_key);
            if (!keep) {
                keep = [NSMutableDictionary new];
                objc_setAssociatedObject(dev, &nvmtl_surface_keep_key, keep, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            }
            if (!nvmtl_surface_keeps) nvmtl_surface_keeps = nvmtl_surface_owner_weak_identity_set();
            [nvmtl_surface_keeps addObject:keep];
            NVMTLTexture *replaced = keep[key];
            if (replaced) [releaseAfterUnlock addObject:replaced];
            keep[key] = root;
            nvmtl_surface_owner_collect_locked(releaseAfterUnlock);
        }
        [releaseAfterUnlock removeAllObjects];
    }
}
