"""Bake the HYG v4.1 bright stars into a padded cube spatial index."""
import csv
import hashlib
import math
import pathlib
import struct
import sys
import zlib

source = pathlib.Path(sys.argv[1])
assert hashlib.sha256(source.read_bytes()).hexdigest() == 'd9f69fd86bbf90a4e4d52b4c5c53eacfa6dfc0bfdef85bfd94f095e0bebe4ebd'
N = 128
cells = [[] for _ in range(6*N*N)]
count = 0
for star in csv.DictReader(source.open()):
    mag = float(star['mag'])
    if mag > 6.5 or star['id'] == '0':
        continue
    count += 1
    ra = math.radians(15*float(star['ra']))
    dec = math.radians(float(star['dec']))
    bv = float(star['ci'] or 0.65)
    p = [math.cos(ra)*math.cos(dec), math.sin(ra)*math.cos(dec), math.sin(dec)]
    for i in range(3):
        if abs(p[i]) < .5:
            continue
        face = 2*i + int(p[i] < 0)
        x,y = [(1+p[(i+j)%3]/abs(p[i]))*N/2 for j in (1,2)]
        for u in range(max(0,int(x)-1),min(N,int(x)+2)):
            for v in range(max(0,int(y)-1),min(N,int(y)+2)):
                dx,dy = x-u,y-v
                if not (-1 <= dx <= 2 and -1 <= dy <= 2):
                    continue
                distance = math.hypot(max(0,abs(dx-.5)-.5),max(0,abs(dy-.5)-.5))
                if distance > .9:
                    continue
                # Two opaque RGB texels per entry. Preserve subpixel coordinates.
                data = struct.pack('>HHBB',round((dx+1)*21845),round((dy+1)*21845),
                                   round((mag+2)*30),min(255,max(0,round((bv+.5)*100))))
                cells[(face*N+v)*N+u].append((distance,mag,data))

def chunk(kind,data):
    return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data))

rows = bytearray()
for i,cell in enumerate(cells):
    if i%N == 0:
        rows.append(0)
    rows.extend(b''.join(d for _,_,d in sorted(cell)[:8]).ljust(48,b'\0'))
png = b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',N*16,N*6,8,2,0,0,0))
pathlib.Path('scenes/shared/stars.png').write_bytes(png+chunk(b'IDAT',zlib.compress(rows,9))+chunk(b'IEND',b''))
print(count,'stars, maximum central occupancy',max(sum(d == 0 for d,_,_ in cell) for cell in cells))
