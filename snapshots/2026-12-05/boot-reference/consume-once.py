#!/usr/bin/python3
"""Consume one reviewed next-boot admission before any GPU initialization."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import tempfile
import time
import uuid

GPU = Path('/Users/Shared/gpu')
PROFILE = GPU / 'resource-repair-20261205'
TOKEN = GPU / 'resource-repair-once.json'
OFF = GPU / 'phxboot-off'
MANIFEST = PROFILE / 'deployment-manifest.json'
LIVE = Path('/System/Library/CoreServices/CoreTypes.bundle/Contents/Library/PhxGPU')
REQUIRED_DEPENDENCIES = ['phxctl/phxctl', 'phxctl/mesboot', 'display-layout-guard.py',
    'fw/gc_11_0_1_imu.bin', 'fw/gc_11_0_1_me.bin', 'fw/gc_11_0_1_mec.bin',
    'fw/gc_11_0_1_mes1.bin', 'fw/gc_11_0_1_mes_2.bin', 'fw/gc_11_0_1_pfp.bin',
    'fw/gc_11_0_1_rlc.bin', 'fw/psp_13_0_4_toc.bin', 'fw/sdma_6_0_1.bin']


def digest(path):
    value = hashlib.sha256()
    with path.open('rb') as source:
        for chunk in iter(lambda: source.read(65536), b''):
            value.update(chunk)
    return value.hexdigest()


def trusted_regular(path):
    info = path.lstat()
    return stat.S_ISREG(info.st_mode) and info.st_uid == 0 and not info.st_mode & 0o022


def trusted_directory(path):
    info = path.lstat()
    return stat.S_ISDIR(info.st_mode) and info.st_uid == 0 and not info.st_mode & 0o022


def command(argv, timeout=15):
    return subprocess.run(argv, capture_output=True, text=True, timeout=timeout)


def unarmed():
    result = command(['/usr/sbin/nvram', 'phxfb-boot'])
    return result.returncode != 0 and '(iokit/common) data was not found' in result.stderr


def disarm_and_verify(force=False):
    if not unarmed():
        if command(['/usr/sbin/nvram', '-d', 'phxfb-boot']).returncode:
            return False
        force = True
    if force:
        if command(['/usr/sbin/nvram', 'IONVRAM-FORCESYNCNOW-PROPERTY=phxfb']).returncode:
            return False
        if command(['/bin/sync']).returncode:
            return False
    return unarmed()


def sync_directory(path):
    descriptor = os.open(path, os.O_RDONLY)
    try:
        os.fsync(descriptor)
    finally:
        os.close(descriptor)


def consume_token(token, expected_digest):
    if not trusted_directory(GPU) or not trusted_directory(PROFILE):
        return False
    if not trusted_regular(TOKEN) or digest(TOKEN) != expected_digest:
        return False
    destination = PROFILE / ('consumed-' + token['nonce'] + '.json')
    if destination.exists():
        return False
    os.rename(TOKEN, destination)
    sync_directory(GPU)
    sync_directory(PROFILE)
    return command(['/bin/sync']).returncode == 0


def admit_once(checks, consume, wait_attach, disarm, verify=lambda: True, unarmed_now=lambda: False):
    trusted = checks.get('trustedToken')
    disarmed, consumed = False, False
    if trusted:
        try:
            consumed = consume()
        except Exception:
            pass
    else:
        try:
            if unarmed_now():
                return False, 'No one-shot admission; NVRAM is already unarmed'
        except Exception:
            pass
    try:
        checks['nativeAttached'] = wait_attach()
    except Exception:
        checks['nativeAttached'] = False
    try:
        disarmed = disarm()
    except Exception:
        pass
    checks['disarmed'] = bool(disarmed)
    checks['consumed'] = bool(consumed)
    if not trusted:
        return False, ('No one-shot admission; stale arming cleared' if disarmed
                       else 'No one-shot admission; stale arming cleanup unconfirmed')
    if not disarmed or not consumed:
        return False, 'NVRAM disarm or one-shot consumption was not confirmed'
    if not all(checks.values()):
        return False, 'Admission checks rejected this boot'
    try:
        if not verify():
            return False, 'Artifact or native metadata verification rejected this boot'
    except Exception:
        return False, 'Post-consumption verification raised an error'
    return True, 'One boot admitted; next boot remains basic'


def allowed_read(path):
    return (path == GPU / 'phxboot.sh' or path.is_relative_to(PROFILE)
            or path.is_relative_to(LIVE) or path.is_relative_to(GPU / 'phxctl')
            or path.is_relative_to(GPU / 'fw') or path == GPU / 'display-layout-guard.py')


def artifact_checks(manifest):
    files = manifest['bootFilesSHA256']
    required = {str(GPU / 'phxboot.sh'), str(PROFILE / 'consume-once.py'),
                str(PROFILE / 'full.once.sh'), str(PROFILE / 'bringup5.once.sh'),
                str(LIVE / 'NVMTLDriver.bundle/Contents/MacOS/NVMTLDriver'),
                str(LIVE / 'NVMTLDriver.bundle/Contents/_CodeSignature/CodeResources'),
                str(LIVE / 'nvmtl/libvulkan_radeon.dylib')}
    required.update(str(GPU / relative) for relative in REQUIRED_DEPENDENCIES)
    if not required.issubset(files):
        return False
    for name, expected in files.items():
        path = Path(name)
        if not path.is_absolute() or '..' in path.parts or not allowed_read(path):
            return False
        if not re.fullmatch('[0-9a-f]{64}', expected) or not trusted_regular(path) or digest(path) != expected:
            return False
    return manifest['ABI'] == [1, 12] and manifest['physicalDisplay'] == [3840, 2160]


def wait_native_attach():
    deadline = time.monotonic() + 45
    while time.monotonic() < deadline:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            break
        result = command(['/usr/sbin/ioreg', '-r', '-c', 'PhxAMDFB', '-l', '-w0', '-d1'],
                         timeout=min(3, remaining))
        widths = re.findall(r'"PhxFBWidth" = (\d+)', result.stdout)
        heights = re.findall(r'"PhxFBHeight" = (\d+)', result.stdout)
        if not result.returncode and widths == ['3840'] and heights == ['2160']:
            return True
        remaining = deadline - time.monotonic()
        if remaining > 0:
            time.sleep(min(1, remaining))
    return False


def native_metadata(manifest):
    expected = str(uuid.UUID(manifest['kernelUUID'])).upper()
    loaded = command(['/usr/bin/kmutil', 'showloaded', '--list-only'])
    if loaded.returncode or not any('org.drip.PhxBringup' in line and expected in line.upper()
                                     for line in loaded.stdout.splitlines()):
        return False
    clients = command(['/usr/sbin/ioreg', '-r', '-c', 'PhxAMDFB', '-l', '-w0', '-d2'])
    if clients.returncode or 'IOFramebufferUserClient' in clients.stdout:
        return False
    kernel = command(['/usr/sbin/ioreg', '-r', '-c', 'PhxBringup', '-l', '-w0'])
    return (not kernel.returncode and '"phx-build" = 48' in kernel.stdout
            and '"phx-psp-layout" = "4k-v1"' in kernel.stdout
            and '"phx-vcn-port" = "4k-main-v1"' in kernel.stdout)


def record_status(result):
    temporary = None
    try:
        if not trusted_directory(GPU) or not trusted_directory(PROFILE):
            return False
        handle, temporary = tempfile.mkstemp(prefix='.boot-admission.', dir=PROFILE)
        with os.fdopen(handle, 'w') as output:
            json.dump(result, output, indent=2)
            output.write('\n')
            output.flush()
            os.fsync(output.fileno())
        os.replace(temporary, PROFILE / 'boot-admission.json')
        temporary = None
        sync_directory(PROFILE)
        return True
    except Exception:
        return False
    finally:
        if temporary is not None:
            os.unlink(temporary)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reject', action='store_true')
    args = parser.parse_args()
    if os.geteuid() != 0:
        raise SystemExit('Root is required; no admission is possible')
    checks = dict(trustedToken=False, manifest=False, nativeAttached=False,
                  basicProtection=False, trustedDirectories=False, previousAttempt=not args.reject)
    deep_checks = dict(artifacts=False, nativeMetadata=False)
    token, token_digest, manifest = None, None, None
    try:
        checks['basicProtection'] = trusted_regular(OFF)
        checks['trustedDirectories'] = trusted_directory(GPU) and trusted_directory(PROFILE)
        if checks['trustedDirectories'] and trusted_regular(TOKEN):
            token = json.loads(TOKEN.read_text())
            token_digest = digest(TOKEN)
            checks['trustedToken'] = (token.get('formatVersion') == 1
                and re.fullmatch('[0-9a-f]{32}', token.get('nonce', '')) is not None
                and re.fullmatch('[0-9a-f]{64}', token.get('manifestSHA256', '')) is not None)
        if checks['trustedToken'] and not args.reject and trusted_regular(MANIFEST):
            checks['manifest'] = digest(MANIFEST) == token['manifestSHA256']
            if checks['manifest']:
                manifest = json.loads(MANIFEST.read_text())
    except Exception as error:
        print('Admission metadata rejected:', str(error), flush=True)
    def verify_after_consumption():
        deep_checks['artifacts'] = artifact_checks(manifest)
        if deep_checks['artifacts']:
            deep_checks['nativeMetadata'] = native_metadata(manifest)
        return all(deep_checks.values())

    admitted, reason = admit_once(checks,
        lambda: consume_token(token, token_digest), wait_native_attach,
        lambda: disarm_and_verify(force=bool(checks['trustedToken'])),
        verify_after_consumption, unarmed)
    result = dict(admitted=admitted, reason=reason, checks=checks, deepChecks=deep_checks, recordedUnix=time.time(),
                  GPUInitialized=False, automaticallyRebooted=False, persistentEnablement=False)
    if not record_status(result):
        admitted = False
        result.update(admitted=False, reason='Admission receipt was not written safely')
    print(json.dumps(result), flush=True)
    raise SystemExit(0 if admitted else 75)


if __name__ == '__main__':
    main()
