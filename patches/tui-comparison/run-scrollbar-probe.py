#!/usr/bin/env python3
import os, pathlib, re, shutil, subprocess, sys, time
root = pathlib.Path(__file__).resolve().parents[2]
out = root / 'tmp/tui-comparison/task63/replays'
exe = root / 'tmp/tui-comparison/task63/build/TuiScrollBarProbe'
if out.exists(): shutil.rmtree(out)
out.mkdir(parents=True)

def tm(sock, *args):
 return subprocess.check_output(['tmux','-L',sock,*args])

def stable(sock, marker):
 deadline=time.monotonic()+15; previous=None; count=0
 while time.monotonic()<deadline:
  data=tm(sock,'capture-pane','-p','-e','-t','probe')
  if marker in data and data==previous:
   count+=1
   if count==3:return data
  else:count=0
  previous=data; time.sleep(.1)
 raise RuntimeError('timeout waiting for '+repr(marker))

for replay in (1,2):
 dest=out / str(replay); dest.mkdir(); sock=f'task63-{os.getpid()}-{replay}'
 try:
  cmd=f'env TERM=xterm-256color {exe}'
  tm(sock,'new-session','-d','-s','probe','-x','80','-y','25',cmd)
  initial=stable(sock,b'SCROLLBAR READY')
  (dest/'initial.ansi').write_bytes(initial)
  plain=tm(sock,'capture-pane','-p','-t','probe'); (dest/'initial.txt').write_bytes(plain)
  # SGR mouse coordinates are 1-based; click the first thumb and drag to its last possible cell.
  for seq in ('1b5b3c303b353b354d','1b5b3c33323b353b31314d','1b5b3c303b353b31316d'):
   tm(sock,'send-keys','-t','probe','-H',*([seq[i:i+2] for i in range(0,len(seq),2)])); time.sleep(.15)
  drag=stable(sock,b'DRAG VALUE=6')
  (dest/'drag.ansi').write_bytes(drag)
  (dest/'drag.txt').write_bytes(tm(sock,'capture-pane','-p','-t','probe'))
  tm(sock,'send-keys','-t','probe','q')
 finally:
  subprocess.run(['tmux','-L',sock,'kill-server'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
left=out/'1'; right=out/'2'
for p in left.iterdir():
 if p.read_bytes() != (right/p.name).read_bytes():raise RuntimeError('non-deterministic '+p.name)
print('Two replay trees byte-identical:', ', '.join(sorted(p.name for p in left.iterdir())))

def cells(data):
 result = {}; x=y=0; bg=None; i=0
 while i < len(data):
  if data[i:i+2] == b"\x1b[":
   m=re.match(rb"\x1b\[([0-9;]*)m", data[i:])
   if not m: raise RuntimeError("unexpected escape")
   vals=[int(v or b"0") for v in m.group(1).split(b";")]; j=0
   while j < len(vals):
    n=vals[j]
    if n in (0,49): bg=None
    elif n==48 and j+4 < len(vals) and vals[j+1]==2:
     bg=tuple(vals[j+2:j+5]); j+=4
    elif n in (38,48) and j+2<len(vals) and vals[j+1]==5: j+=2
    elif n==38 and j+4<len(vals) and vals[j+1]==2: j+=4
    j+=1
   i+=len(m.group(0)); continue
  ch=data[i]; i+=1
  if ch==10: y+=1; x=0
  elif ch>=32: result[(x,y)]=(chr(ch),bg); x+=1
 return result
initial=cells((left/'initial.ansi').read_bytes()); dragged=cells((left/'drag.ansi').read_bytes())
expected=[(4,4,7),(12,7,10),(20,10,13),(28,4,4),(36,9,9),(44,13,13)]
rows=[]
for x,start,end in expected:
 assert initial[(x,3)][0]=='^' and initial[(x,14)][0]=='v', (x,'arrows')
 actual=[y for y in range(4,14) if initial.get((x,y),(None,None))[1]==(96,96,96)]
 assert actual==list(range(start,end+1)), (x,actual,start,end)
 rows.append(f'x={x} arrows=3,14 thumb={start}..{end} length={len(actual)}')
actual=[y for y in range(4,14) if dragged.get((4,y),(None,None))[1] in ((96,96,96),(211,215,207))]
assert actual==[10,11,12,13], actual
rows.append('drag x=4 thumb=10..13 logical=6')
(out/'measurement.txt').write_text('\n'.join(rows)+'\n')
print('\n'.join(rows))
for x,start,end in [(4,5,8),(22,26,29),(40,47,50)]:
 assert initial[(x,17)][0]=='<' and initial[(x+11,17)][0]=='>', (x,'horizontal arrows')
 actual=[xx for xx in range(x+1,x+11) if initial.get((xx,17),(None,None))[1]==(96,96,96)]
 assert actual==list(range(start,end+1)), (x,actual)
 print(f'horizontal y=17 arrows={x},{x+11} thumb={start}..{end} length={len(actual)}')
