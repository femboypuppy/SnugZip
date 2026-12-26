#!/usr/bin/env python3
"""Draws every SnugZip icon from the shapes below. Needs rsvg-convert and Pillow.

Run from anywhere:  python3 assets/make_icons.py
Outputs .ico/.bmp files into the source tree and .svg/.png files into assets/.
All artwork here is original to SnugZip (LGPL-2.1-or-later).
"""
import io, os, struct, subprocess
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UI = os.path.join(ROOT, 'CPP/7zip/UI')
OUT_TB = os.path.join(UI, 'SnugZip/Icons')
OUT_FMT = os.path.join(ROOT, 'CPP/7zip/Archive/Icons')
ASSETS = os.path.join(ROOT, 'assets')


def png(svg, size):
    r = subprocess.run(['rsvg-convert', '-w', str(size), '-h', str(size)],
                       input=svg.encode(), capture_output=True, check=True)
    return Image.open(io.BytesIO(r.stdout)).convert('RGBA')


def dib(im):
    """32-bit icon DIB with an AND mask, for the small sizes old shells still read."""
    w, h = im.size
    px = im.transpose(Image.FLIP_TOP_BOTTOM).tobytes('raw', 'BGRA')
    row = ((w + 31) // 32) * 4
    alpha = im.getchannel('A').transpose(Image.FLIP_TOP_BOTTOM).load()
    mask = bytearray(row * h)
    for y in range(h):
        for x in range(w):
            if alpha[x, y] == 0:
                mask[y * row + x // 8] |= 0x80 >> (x % 8)
    return struct.pack('<IiiHHIIiiII', 40, w, h * 2, 1, 32, 0, len(px) + len(mask), 0, 0, 0, 0) + px + bytes(mask)


def ico(path, svg_for_size, sizes):
    blobs = []
    for s in sizes:
        im = png(svg_for_size(s), s)
        if s >= 48:
            b = io.BytesIO()
            im.save(b, 'PNG', optimize=True)
            blobs.append(b.getvalue())
        else:
            blobs.append(dib(im))
    off = 6 + 16 * len(sizes)
    head = struct.pack('<HHH', 0, 1, len(sizes))
    for s, b in zip(sizes, blobs):
        head += struct.pack('<BBBBHHII', s & 255, s & 255, 0, 0, 1, 32, len(b), off)
        off += len(b)
    with open(path, 'wb') as f:
        f.write(head + b''.join(blobs))


# ---------- logo: a parcel tucked in by a zip, with a heart for a pull tab ----------

def logo(size=256, badge=''):
    small = size <= 24
    teeth = '' if small else ''.join(
        f'<rect x="{x}" y="{y}" width="17" height="9" rx="3" fill="#fff"/>'
        for i, y in enumerate(range(26, 122, 14)) for x in ([112] if i % 2 else [127]))
    track = '<rect x="110" y="20" width="36" height="116" fill="#4a2a7a"/>' if small else \
            '<rect x="104" y="16" width="48" height="112" fill="#4a2a7a"/>'
    return f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256">
<defs><linearGradient id="g" x1="0" y1="0" x2="1" y2="1">
<stop offset="0" stop-color="#ff9a76"/><stop offset=".55" stop-color="#e85d8a"/><stop offset="1" stop-color="#7c4dcc"/></linearGradient>
<linearGradient id="b" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".34"/><stop offset="1" stop-color="#fff" stop-opacity=".12"/></linearGradient></defs>
<rect x="16" y="16" width="224" height="224" rx="54" fill="url(#g)"/>
<path d="M16 150 Q128 104 240 150 V186 a54 54 0 0 1 -54 54 H70 a54 54 0 0 1 -54 -54z" fill="url(#b)"/>
{track}{teeth}
<path d="M128 214 C84 180 84 134 110 132 C121 131 126 138 128 144 C130 138 135 131 146 132 C172 134 172 180 128 214z" fill="#fff"/>
{badge}</svg>'''


UNINSTALL_BADGE = ('<circle cx="190" cy="190" r="58" fill="#d13438" stroke="#fff" stroke-width="10"/>'
                   '<path d="M168 168l44 44M212 168l-44 44" stroke="#fff" stroke-width="16" stroke-linecap="round"/>')

# ---------- toolbar: 24-unit line glyphs, one accent stroke ----------
# F = foreground, A = accent, S = soft accent fill

BOX = '<path d="M4 8.5 5.6 4.8A1.3 1.3 0 0 1 6.8 4h7.9a1.3 1.3 0 0 1 1.2.8L17.5 8.5V11" stroke="F"/><path d="M4 8.5h13.5M4 8.5V18a2 2 0 0 0 2 2h4.5" stroke="F"/>'
GLYPHS = {
    'Add': BOX + '<circle cx="17" cy="17" r="5" fill="S" stroke="A"/><path d="M17 14.6v4.8M14.6 17h4.8" stroke="A"/>',
    'Extract': '<path d="M4 13v5a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-5" stroke="F"/><path d="M4 13h4.2l1.4 2.4h4.8l1.4-2.4H20" stroke="F"/><path d="M12 11.5V3.5M8.6 6.7 12 3.3l3.4 3.4" stroke="A"/>',
    'Test': '<path d="M12 3.4 19 6v5.4c0 4.4-3 7.6-7 9.2-4-1.6-7-4.8-7-9.2V6z" fill="S" stroke="F"/><path d="m8.6 12 2.4 2.5 4.5-4.8" stroke="A"/>',
    'Copy': '<rect x="8.5" y="8.5" width="11.5" height="11.5" rx="2" fill="S" stroke="A"/><path d="M15.5 5.6A2 2 0 0 0 13.6 4H6a2 2 0 0 0-2 2v7.6a2 2 0 0 0 1.6 1.9" stroke="F"/>',
    'Move': '<path d="M20 10V8.5a2 2 0 0 0-2-2h-6.2L9.9 4.6A2 2 0 0 0 8.5 4H6a2 2 0 0 0-2 2v11.5a2 2 0 0 0 2 2h4" stroke="F"/><path d="M12.5 16.5H20.5M17.3 13.2l3.3 3.3-3.3 3.3" stroke="A"/>',
    'Delete': '<path d="M4.5 6.8h15M9.2 6.6V5a1.5 1.5 0 0 1 1.5-1.5h2.6A1.5 1.5 0 0 1 14.8 5v1.6" stroke="F"/><path d="M6.3 7l.9 11.7a2 2 0 0 0 2 1.8h5.6a2 2 0 0 0 2-1.8L17.7 7" stroke="F"/><path d="M10.3 10.7v5.8M13.7 10.7v5.8" stroke="R"/>',
    'Info': '<circle cx="12" cy="12" r="8.5" fill="S" stroke="F"/><path d="M12 11.2v5" stroke="A"/><circle cx="12" cy="8" r="1.05" fill="A"/>',
    'Up': '<path d="M12 20V4.6M5.6 11 12 4.4l6.4 6.6" stroke="F"/>',
}
PALETTE = {  # foreground, accent, soft fill, danger
    'Light': ('#2b2b2b', '#c2386b', '#fbe4ec', '#c42b1c'),
    'Dark': ('#e8e8e8', '#ff8fb1', '#4a2c39', '#ff99a4'),
}


def glyph(name, theme, size):
    f, a, s, r = PALETTE[theme]
    w = 1.75 if size <= 20 else 1.5
    body = GLYPHS[name]
    for k, v in (('"F"', f), ('"A"', a), ('"S"', s), ('"R"', r)):
        body = body.replace(k, f'"{v}"')
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke-width="{w}" '
            f'stroke-linecap="round" stroke-linejoin="round">{body}</svg>')


# ---------- file types: a zipped page, coloured by family ----------

ARCHIVE, STREAM, PACKAGE, DISK = '#e0527f', '#7c4dcc', '#0f8b8d', '#3b6fd4'
FORMATS = {
    '7z': '#d8436f', 'zip': '#e8912d', 'rar': '#9a3fb5', 'arj': ARCHIVE, 'cab': ARCHIVE, 'lzh': ARCHIVE,
    'tar': '#8a6240', 'cpio': '#8a6240', 'split': '#5f6b7a',
    'bz2': STREAM, 'gz': STREAM, 'xz': STREAM, 'z': STREAM, 'lzma': STREAM, 'zst': STREAM,
    'rpm': PACKAGE, 'deb': PACKAGE, 'xar': PACKAGE, 'wim': PACKAGE,
    'iso': DISK, 'dmg': DISK, 'hfs': DISK, 'vhd': DISK, 'fat': DISK, 'ntfs': DISK, 'squashfs': DISK, 'apfs': DISK,
}
LABEL = {'split': '001', 'squashfs': 'SQFS'}
FONT = 'font-family="DejaVu Sans" font-weight="bold" fill="#fff" text-anchor="middle"'


def filetype(name, size):
    c = FORMATS[name]
    t = LABEL.get(name, name.upper())
    if size <= 24:  # tile only: at this size the label is the icon
        fs = {1: 44, 2: 34, 3: 25.5}.get(len(t), 19.5)
        return f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64">
<rect x="2" y="4" width="60" height="56" rx="12" fill="{c}"/>
<path d="M14 11h7M25 11h7M36 11h7M47 11h4" stroke="#fff" stroke-opacity=".8" stroke-width="5"/>
<text x="32" y="{37 + fs * .36}" font-size="{fs}" {FONT}>{t}</text></svg>'''
    fs = {1: 24, 2: 20, 3: 17}.get(len(t), 13.5)
    teeth = ''.join(f'<rect x="{29 if i % 2 else 32}" y="{y}" width="4" height="2.4" rx=".8" fill="#fff"/>'
                    for i, y in enumerate((6.5, 10, 13.5, 17, 20.5)))
    return f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64">
<path d="M12 7a5 5 0 0 1 5-5h23l12 12v43a5 5 0 0 1-5 5H17a5 5 0 0 1-5-5z" fill="#fcfcfd" stroke="#aab1bc" stroke-width="1.4"/>
<path d="M40 2v8a4 4 0 0 0 4 4h8" fill="#e4e7ec" stroke="#aab1bc" stroke-width="1.4" stroke-linejoin="round"/>
<rect x="27.5" y="2.7" width="10" height="21" fill="{c}"/>{teeth}
<path d="M32.5 33c-6-4.6-6-9.4-3-9.7 1.7-.1 2.6 1 3 1.9.4-.9 1.3-2 3-1.9 3 .3 3 5.100-3 9.700z" fill="{c}"/>
<rect x="4" y="36" width="56" height="20" rx="5" fill="{c}"/>
<text x="32" y="{46 + fs * .36}" font-size="{fs}" {FONT}>{t}</text></svg>'''


def main():
    os.makedirs(OUT_TB, exist_ok=True)
    full = (16, 20, 24, 32, 40, 48, 64, 256)
    ico(os.path.join(OUT_TB, 'SnugZip.ico'), logo, full)
    ico(os.path.join(OUT_TB, 'Uninstall.ico'), lambda s: logo(s, UNINSTALL_BADGE), (16, 24, 32, 48, 256))
    with open(os.path.join(ASSETS, 'logo.svg'), 'w') as f:
        f.write(logo())
    png(logo(), 256).save(os.path.join(ASSETS, 'logo.png'), optimize=True)
    for n, s in (('StoreLogo', 50), ('Square44x44Logo', 44), ('Square150x150Logo', 150)):
        png(logo(s), s).save(os.path.join(ROOT, 'packaging/Assets', n + '.png'), optimize=True)
    for theme in PALETTE:
        for g in GLYPHS:
            ico(os.path.join(OUT_TB, g + theme + '.ico'), lambda s: glyph(g, theme, s), (16, 20, 24, 28, 32, 40, 48, 64))
    for n in FORMATS:
        ico(os.path.join(OUT_FMT, n + '.ico'), lambda s: filetype(n, s), (16, 24, 32, 48, 256))
    # classic context menu: 16x16 on the menu colour the old LoadBitmap call expects
    im = Image.new('RGB', (16, 16), (240, 240, 240))
    m = png(logo(16), 16)
    im.paste(m, (0, 0), m)


if __name__ == '__main__':
    main()
