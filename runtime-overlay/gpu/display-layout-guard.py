#!/usr/bin/python3
"""Admit one firmware scanout before any GPU bootstrap write. Does not change display timing."""
import argparse
import json
import re
import struct
import subprocess
from pathlib import Path

MIB = 1024 * 1024
PSP_OFFSET = 0x2200000
# Exact bootstrap scratch windows used by the pinned build-34 user tools.
RESERVATIONS = [('PSP ring/command/fence', PSP_OFFSET, 0x10000),
                ('SDMA debug ring', 0x2000000, 0x2000),
                ('GART and MES queues', 0x2400000, 0x400000),
                ('firmware staging', 0x4000000, 0x1000000),
                ('PSP TMR', 0x8000000, 0x4000000)]

def validate(width, height, pitch, offset, memory_size, fb_size, aperture, reservations=RESERVATIONS):
    if not (0 < width <= pitch <= 16384 and 0 < height <= 16384):
        raise ValueError('Unrecognized firmware dimensions or pitch')
    size = max(pitch * 4 * height, memory_size)
    if size > 32 * MIB or offset < 0 or offset + size > min(fb_size, aperture):
        raise ValueError('Firmware scanout exceeds the reviewed framebuffer mapping')
    for name, start, length in reservations:
        if offset < start + length and start < offset + size:
            raise ValueError('Firmware scanout overlaps ' + name)
    return {'width': width, 'height': height, 'pitchPixels': pitch, 'offset': offset,
            'bytes': size, 'PSPOffset': PSP_OFFSET}

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, default=Path("/Users/Shared/gpu/display-layout-current.json"))
    args = parser.parse_args()
    gpu = Path('/Users/Shared/gpu')
    def run(args):
        p = subprocess.run(args, capture_output=True, text=True, timeout=20)
        if p.returncode:
            raise RuntimeError(p.stderr or p.stdout)
        return p.stdout
    layout = run(['/usr/sbin/ioreg', '-r', '-c', 'PhxBringup', '-l', '-w0'])
    def number(name):
        values = re.findall(r'"' + re.escape(name) + r'" = (\d+)', layout)
        if len(values) != 1:
            raise ValueError('Unique metadata missing: ' + name)
        return int(values[0])
    build = number('phx-build')
    if build not in (34, 48) or '"phx-psp-layout" = "4k-v1"' not in layout:
        raise ValueError('Expected the reviewed 4K kernel layout')
    if number('phx-psp-ring-offset') != PSP_OFFSET:
        raise ValueError('Kernel PSP reservation differs from the bootstrap')
    if build == 48 and '"phx-vcn-port" = "4k-main-v1"' not in layout:
        raise ValueError('Unrecognized build-48 VCN port')
    fb = run(['/usr/sbin/ioreg', '-r', '-c', 'IOFramebuffer', '-l', '-w0', '-d1'])
    if len(re.findall(r'^\+-o ', fb, re.M)) != 1:
        raise ValueError('Only one framebuffer is admitted in this trial')
    w = re.search(r'"PhxFBWidth" = (\d+)', fb)
    h = re.search(r'"PhxFBHeight" = (\d+)', fb)
    if w and h:
        width, height = int(w[1]), int(h[1])
    else:
        mode = re.search(r'"DM"=<([0-9a-fA-F]+)>', fb)
        if not mode:
            raise ValueError('No firmware mode geometry')
        width, height = struct.unpack('<II', bytes.fromhex(mode[1])[:8])
    memory = re.search(r'"IOFBMemorySize" = (\d+)', fb)
    memory_size = int(memory[1]) if memory else 0
    # Linux v6.17 dcn_3_1_4_offset.h HUBPREQ0..3 primary/high, in-use/high, pitch.
    relative = [(0x60a,0x60b,0x625,0x626,0x607),
                (0x6e6,0x6e7,0x701,0x702,0x6e3),
                (0x7c2,0x7c3,0x7dd,0x7de,0x7bf),
                (0x89e,0x89f,0x8b9,0x8ba,0x89b)]
    regs = [0x34c0 + x for row in relative for x in row]
    result = run([str(gpu / 'phxctl/phxctl'), 'regs'] + [hex(x) for x in regs])
    values = {int(k,16):int(v,16) for k,v in re.findall(r'^0x([0-9a-fA-F]+): 0x([0-9a-fA-F]+)$', result, re.M)}
    if len(values) != len(regs):
        raise ValueError('Incomplete display-address register capture')
    active = []
    for i, row in enumerate(relative):
        lo,hi,il,ih,pi = [values[0x34c0 + x] for x in row]
        address, inuse = lo | hi << 32, il | ih << 32
        if address or inuse:
            if address != inuse or pi >= 16384:
                raise ValueError('Unrecognized or changing display plane')
            active.append((i,address,pi+1))
    if len(active) != 1:
        raise ValueError('This trial requires exactly one active display plane')
    pipe,address,pitch = active[0]
    record = validate(width,height,pitch,address-number('phx-fb-mc-base'),memory_size,
                      number('phx-fb-size'),number('phx-fb-aper-len'))
    record['pipe'] = pipe
    record['readOnlyPreflightPassed'] = True
    args.output.write_text(json.dumps(record,indent=2)+'\n')
    print('display-layout: admitted {}x{}; PSP bootstrap outside scanout'.format(width,height))

if __name__ == '__main__':
    main()
