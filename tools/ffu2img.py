#!/usr/bin/env python3
"""Convert a Windows Phone / Windows 10 Mobile FFU into a raw (sparse) disk image.

    ffu2img.py <in.ffu> <out.img>

FFU layout (v1 and v2 store headers), each section padded to the chunk size:
  SECURITY_HEADER  "SignedImage " + catalog + hash table
  IMAGE_HEADER     "ImageFlash  " + manifest (text)
  STORE_HEADER     + validate descriptors + write descriptors
  data blocks      in write-descriptor order
A write descriptor: u32 location_count, u32 block_count, then location_count
x (u32 disk_access_method: 0 = from start, 2 = from end; u32 block_index).
"""
import os
import struct
import sys


def pad(off, chunk):
    return (off + chunk - 1) // chunk * chunk


def main():
    src, dst = sys.argv[1], sys.argv[2]
    f = open(src, 'rb')

    cb, sig, chunk_kb, alg, cat_size, hash_size = struct.unpack('<I12sIIII', f.read(32))
    assert sig == b'SignedImage ', sig
    chunk = chunk_kb * 1024
    off = pad(cb + cat_size + hash_size, chunk)

    f.seek(off)
    cb, sig, manifest_len, img_chunk = struct.unpack('<I12sII', f.read(24))
    assert sig == b'ImageFlash  ', sig
    f.seek(off + cb)
    manifest = f.read(manifest_len).decode('ascii', 'replace')
    off = pad(off + cb + manifest_len, chunk)

    f.seek(off)
    hdr = f.read(248)
    (update_type, major, minor, ff_major, ff_minor) = struct.unpack_from('<IHHHH', hdr, 0)
    platform = hdr[12:12 + 192].split(b'\0')[0].decode('ascii', 'replace')
    (block_size, wd_count, wd_len, vd_count, vd_len) = struct.unpack_from('<IIIII', hdr, 204)
    store_hdr_len = 248
    if major >= 2:
        # NumOfStores u16, StoreIndex u16, StorePayloadSize u64, DevicePathLength u16, DevicePath
        raise SystemExit('FFU v2 (multi-store) not supported by this tool')
    print(f'FFU store v{major}.{minor}, platform "{platform}", block {block_size}, '
          f'{wd_count} write descriptors')

    f.seek(off + store_hdr_len + vd_len)
    descs = []
    raw = f.read(wd_len)
    p = 0
    for _ in range(wd_count):
        loc_count, blk_count = struct.unpack_from('<II', raw, p)
        p += 8
        locs = []
        for _ in range(loc_count):
            locs.append(struct.unpack_from('<II', raw, p))
            p += 8
        descs.append((blk_count, locs))
    off = pad(off + store_hdr_len + vd_len + wd_len, chunk)

    # Disk size: the highest "from start" block (from-end blocks need it)
    max_block = 0
    for blk_count, locs in descs:
        for method, index in locs:
            if method == 0:
                max_block = max(max_block, index + blk_count)
    disk_size = max_block * block_size
    out = open(dst, 'wb')
    out.truncate(disk_size)

    f.seek(off)
    written = 0
    for blk_count, locs in descs:
        data = f.read(blk_count * block_size)
        for method, index in locs:
            if method == 0:
                pos = index * block_size
            elif method == 2:
                pos = disk_size - (index + 1) * block_size
                # GPT backup header etc.: "index" counts blocks from the end
            else:
                continue
            out.seek(pos)
            out.write(data)
        written += len(data)

    out.close()
    with open(dst + '.manifest.txt', 'w') as m:
        m.write(manifest)
    print(f'{dst}: {disk_size / 2**30:.2f} GiB disk, {written / 2**20:.0f} MiB of data')


if __name__ == '__main__':
    main()
