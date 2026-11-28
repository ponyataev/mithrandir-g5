#!/usr/bin/env python3
"""List / extract the files of UEFI firmware volumes (handles LZMA-guided and FV_IMAGE sections).
usage: fvdump.py <image> [outdir]"""
import sys, struct, lzma, uuid, os

LZMA_GUID = uuid.UUID('EE4E5898-3914-4259-9D6E-DC7BD79403CF')
FTYPES = {1:'RAW',2:'FREEFORM',3:'SEC',4:'PEI_CORE',5:'DXE_CORE',6:'PEIM',7:'DRIVER',8:'COMBINED',9:'APP',0xa:'MM',0xb:'FV_IMAGE',0xf0:'PAD'}
MACH = {0x14c:'IA32',0x1c2:'ARM-Thumb',0x1c4:'ARMv7',0xaa64:'AARCH64',0x8664:'X64'}
found = []

def g(b, o): return uuid.UUID(bytes_le=bytes(b[o:o+16]))

def pe_machine(b):
    if b[:2] == b'MZ':
        o = struct.unpack_from('<I', b, 0x3c)[0]
        if b[o:o+4] == b'PE\0\0': return MACH.get(struct.unpack_from('<H', b, o+4)[0], hex(struct.unpack_from('<H', b, o+4)[0]))
    if b[:2] == b'VZ':
        return MACH.get(struct.unpack_from('<H', b, 2)[0], 'TE?') + '(TE)'
    return None

def sections(b, depth, info):
    o = 0
    while o + 4 <= len(b):
        size = int.from_bytes(b[o:o+3], 'little'); typ = b[o+3]; hdr = 4
        if size == 0xffffff: size = struct.unpack_from('<I', b, o+4)[0]; hdr = 8
        if size < hdr: break
        body = b[o+hdr:o+size]
        if typ == 0x02:  # GUID defined
            sg = g(body, 0); doff = struct.unpack_from('<H', body, 16)[0] - hdr
            data = body[doff:]
            if sg == LZMA_GUID:
                p = data[:5]; usize = struct.unpack_from('<Q', data, 5)[0]
                dec = lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=[{'id': lzma.FILTER_LZMA1, 'dict_size': struct.unpack_from('<I', p, 1)[0], 'lc': p[0] % 9, 'lp': (p[0]//9) % 5, 'pb': p[0]//45}])
                sections(dec.decompress(data[13:], usize), depth, info)
            else:
                sections(data, depth, info)
        elif typ == 0x17:  # FV image
            fv(body, depth+1)
        elif typ == 0x15:  # UI
            info['name'] = body.decode('utf-16-le').rstrip('\0')
        elif typ in (0x10, 0x12):  # PE32 / TE
            info['pe'] = body; info['mach'] = pe_machine(body)
        elif typ == 0x13:
            info['depex'] = body
        elif typ == 0x19:
            info.setdefault('raw', body)
        o += (size + 3) & ~3

def fv(b, depth=0):
    if b[40:44] != b'_FVH': return
    flen = struct.unpack_from('<Q', b, 32)[0]; hlen = struct.unpack_from('<H', b, 48)[0]
    ext = struct.unpack_from('<H', b, 52)[0]
    o = hlen
    if ext: o = ext + struct.unpack_from('<I', b, ext+16)[0]
    while o + 24 <= min(flen, len(b)):
        o = (o + 7) & ~7
        if b[o:o+24] == b'\xff'*24: break
        fg = g(b, o); typ = b[o+18]; attr = b[o+19]
        size = int.from_bytes(b[o+20:o+23], 'little'); hdr = 24
        if attr & 1: size = struct.unpack_from('<Q', b, o+24)[0]; hdr = 32
        if size < hdr: break
        info = {'guid': fg, 'type': FTYPES.get(typ, hex(typ))}
        if typ not in (0xf0,):
            body = b[o+hdr:o+size]
            if typ in (1,): info['raw'] = body
            else: sections(body, depth, info)
            found.append(info)
            print('  '*depth + f"{info['type']:9} {fg} {info.get('name','')} {info.get('mach') or ''}")
        o += size


def main():
    out = sys.argv[2] if len(sys.argv) > 2 else None
    d = open(sys.argv[1], 'rb').read()
    i = 0
    while (i := d.find(b'_FVH', i+1)) > 0:
        fv(d[i-40:], 0)
    if out:
        os.makedirs(out, exist_ok=True)
        for f in found:
            n = f.get('name') or str(f['guid'])
            if 'pe' in f: open(os.path.join(out, n + '.efi'), 'wb').write(f['pe'])
            if 'depex' in f: open(os.path.join(out, n + '.depex'), 'wb').write(f['depex'])
            if 'raw' in f and 'pe' not in f: open(os.path.join(out, n + '.raw'), 'wb').write(f['raw'])
        open(os.path.join(out, 'guids.txt'), 'w').write(''.join(f"{f['guid']} {f['type']} {f.get('name','')}\n" for f in found))


if __name__ == '__main__':
    main()
