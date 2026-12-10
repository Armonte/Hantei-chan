#!/usr/bin/env python3
"""DFCI PS3 PANIBin (.pat) -> arcade PAniDataFile (.pat) converter.

PANIBin layout (big endian, see docs/formats/dfci_ps3.md):
  0x00 'PANIBin\\0'  0x08 u8 1, u8 0, u16 0x1234 (BOM)  0x0C u32 size-0x10
  0x10 8 x (u32 offset, u32 count), offsets relative to 0x50:
       [0] textures   32B  (name)
       [1] cutout id->index i32   [2] cutouts   84B
       [3] partset id->index i32  [4] parts     56B
       [5] partsets  232B         [6] i32 cutout id->shape index (PPPP)
       [7] shapes     64B (16 dwords, = VEST params; no VNST names)
Textures: the PS3 pat only names its textures; they live next to it as
<name>.gz (gzip of a plain DDS). RingGame.exe's PAniDataFile loader needs them
embedded, so with --tex every named texture is gunzipped and written as an
arcade PGST block (PGNM, PGTE w/h, PGT2 with the arcade RLE), byte-identical
to the arcade encoder (checked by verify_panibin.py --tex).
Usage: panibin2pat.py in.pat out.pat [--tex DIR ...]
  DIR is searched for <name>.gz then <name> (default: the input pat's folder)."""
import gzip, os, struct, sys

def be(fmt, b, o): return struct.unpack_from('>' + fmt, b, o)
def cstr(b): return b.split(b'\0', 1)[0]

def parse(b):
    assert b[:8] == b'PANIBin\0', 'not PANIBin'
    ver, bom, size = be('HHI', b, 8)
    assert bom == 0x1234 and ver == 0x100
    h = be('16I', b, 0x10); T = [(0x50 + h[i], h[i + 1]) for i in range(0, 16, 2)]
    rec = lambda t, sz, i: b[T[t][0] + i * sz:T[t][0] + (i + 1) * sz]
    tex = [cstr(rec(0, 32, i)) for i in range(T[0][1])]
    ppidx = be('%di' % T[1][1], b, T[1][0]); psidx = be('%di' % T[3][1], b, T[3][0])
    cut = {}
    for cid, k in enumerate(ppidx):
        if k < 0: continue
        r = rec(2, 84, k); d = be('13i', r, 32)
        cut[cid] = dict(name=cstr(r[:32]), tp=d[0], te=d[1] & 0xffffffff, uv=d[2:6], ss=d[6:8], cc=d[8:10], tail=d[10:13])
    sets = {}
    for sid, k in enumerate(psidx):
        if k < 0: continue
        r = rec(5, 232, k); slots = be('40i', r, 32); parts = {}
        for pid, pk in enumerate(slots):
            if pk < 0: continue
            p = rec(4, 56, pk)
            parts[pid] = dict(id=be('i', p, 0)[0], pr=be('i', p, 4)[0], xy=be('2i', p, 8), u16=p[16:20], zm=p[20:28],
                              a3=p[28:44], cl=p[44:48], sp=p[48:52], flags=p[52:56])
        sets[sid] = dict(name=cstr(r[:32]), parts=parts, order=r[192:232])
    shapes = [rec(7, 64, i) for i in range(T[7][1])]
    shp = be('%dI' % T[6][1], b, T[6][0])   # by cutout id, like table 1 (2801/2838 arcade PPPP agree; the rest are content edits)
    for cid, c in cut.items(): c['shape'] = shp[cid] if cid < len(shp) else 0
    return dict(tex=tex, cut=cut, sets=sets, shapes=shapes, unk6=b[T[6][0]:T[6][0] + 4 * T[6][1]])

L = lambda fmt, *v: struct.pack('<' + fmt, *v)
sw = lambda x: b''.join(x[i:i + 4][::-1] for i in range(0, len(x), 4))   # BE dwords -> LE

def enc_set(sid, s):
    o = [b'P_ST', L('I', sid), b'PANA', bytes([len(s['name'])]), s['name']]
    for pid in sorted(s['parts']):
        p = s['parts'][pid]; o += [b'PRST', L('I', pid)]
        if p['xy'] != (0, 0): o += [b'PRXY', L('2i', *p['xy'])]
        if p['flags'][1]: o += [b'PRAL', p['flags'][1:2]]
        if p['flags'][0]: o += [b'PRRV', p['flags'][0:1]]
        if p['flags'][2]: o += [b'PRFL', p['flags'][2:3]]
        if p['zm'] != b'\x3f\x80\0\0\x3f\x80\0\0': o += [b'PRZM', sw(p['zm'])]
        if p['cl'] != b'\xff' * 4: o += [b'PRCL', p['cl'][::-1]]
        if p['sp'] != b'\0' * 4: o += [b'PRSP', p['sp'][::-1]]
        if p['a3'] != b'\0' * 16: o += [b'PRA3', sw(p['a3'])]
        if p['pr']: o += [b'PRPR', L('i', p['pr'])]
        o += [b'PRID', L('i', p['id']), b'PRED']
    return b''.join(o + [b'P_ED'])

def enc_cut(cid, c):
    o = [b'PPST', L('I', cid)]
    if c['name']: o += [b'PPNA', bytes([len(c['name'])]), c['name']]
    if c['cc'] != (0, 0): o += [b'PPCC', L('2i', *c['cc'])]
    o += [b'PPUV', L('4i', *c['uv']), b'PPSS', L('2i', *c['ss'])]
    if c['tp']: o += [b'PPTP', L('i', c['tp'])]
    o += [b'PPTE', L('I', c['te'])]
    if c['tail'][1:3] != (0, 0): o += [b'PPJP', L('2i', *c['tail'][1:3])]
    assert c['tail'][0] == 0, 'cutout %d: unknown nonzero field at +72' % cid
    if c['shape']: o += [b'PPPP', L('i', c['shape'])]
    return b''.join(o + [b'PPED'])

def rle(data):
    """Arcade PGT2 RLE: runs of >=4 bytes, and every run of 0x00, become 00 <value> <count>;
    runs over 255 are split into 255-byte pieces. The last run is always a token, even a
    single non-zero byte (arcade network_bg00.pat ends 00 eb 01; Hantei-chan's
    PartGfx::CompressDDS writes that byte as a literal, which decodes the same)."""
    o = bytearray(); i = 0; n = len(data)
    while i < n:
        v = data[i]; j = i + 1
        while j < n and data[j] == v: j += 1
        run = j - i
        while run > 255: o += bytes((0, v, 255)); run -= 255
        if run >= 4 or v == 0 or j == n: o += bytes((0, v, run))
        else: o += bytes((v,)) * run
        i = j
    return bytes(o)

def dds_kind(dds):
    """-> (w, h, PGT2 type word) from a DDS file (magic + 124-byte header)."""
    assert dds[:4] == b'DDS ', 'not a DDS'
    h, w = struct.unpack_from('<II', dds, 12)
    pf_flags, fourcc, bits = struct.unpack_from('<I4sI', dds, 80)
    if pf_flags & 4:
        assert fourcc in (b'DXT1', b'DXT3', b'DXT5'), 'unsupported fourcc %r' % fourcc
        return w, h, fourcc
    assert bits == 32, 'unsupported %d-bit DDS' % bits
    return w, h, L('I', 21 if pf_flags & 1 else 22)   # D3DFMT A8R8G8B8 / X8R8G8B8

def enc_tex(i, n, dds=None):
    o = b'PGST' + L('I', i) + b'PGNM' + n.ljust(32, b'\0')
    if dds is not None:
        w, h, kind = dds_kind(dds)
        c = b'DDS ' + rle(dds[4:])
        o += b'PGTE' + L('hh', w, h) + b'PGT2' + L('III', len(c) + 16, w, h) + kind
        o += L('6I', 4, 3, 17828863, 0, len(c), len(dds)) + c
    return o + b'PGED'

def find_tex(name, dirs):
    n = name.decode('cp932')
    for d in dirs:
        for f, rd in ((n + '.gz', lambda p: gzip.open(p).read()), (n, lambda p: open(p, 'rb').read())):
            p = os.path.join(d, f)
            if os.path.isfile(p): return rd(p), p
    raise FileNotFoundError('texture %s not found in %s' % (n, dirs))

def enc_ve(sh):
    return b'VEST' + L('II', len(sh), 16) + b''.join(sw(s) for s in sh) + b'VNST' + b'\0' * 32 * len(sh) + b'VEED'

def records(m, texdirs=None):
    r = [('P_ST %d' % k, enc_set(k, v)) for k, v in m['sets'].items()]
    r += [('PPST %d' % k, enc_cut(k, v)) for k, v in m['cut'].items()]
    if m['shapes']: r.append(('VEST', enc_ve(m['shapes'])))
    r += [('PGST %d' % i, enc_tex(i, n, find_tex(n, texdirs)[0] if texdirs else None)) for i, n in enumerate(m['tex']) if n]
    return r

def convert(b, texdirs=None):
    hdr = b'PAniDataFile'.ljust(0x20, b'\0') + b'_STR'
    return hdr + b''.join(x for _, x in records(parse(b), texdirs)) + b'_END'

if __name__ == '__main__':
    a = sys.argv[1:]; dirs = []
    while '--tex' in a:
        k = a.index('--tex'); dirs.append(a[k + 1]); del a[k:k + 2]
    if len(a) != 2: sys.exit(__doc__)
    tex = dirs or [os.path.dirname(os.path.abspath(a[0]))]
    out = convert(open(a[0], 'rb').read(), tex)
    tmp = a[1] + '.tmp'
    with open(tmp, 'wb') as f: f.write(out)
    os.replace(tmp, a[1])
