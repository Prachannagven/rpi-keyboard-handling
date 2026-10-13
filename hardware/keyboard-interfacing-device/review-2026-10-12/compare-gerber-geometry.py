from pathlib import Path
from collections import Counter
import re,json

def parse(p):
 s=p.read_text(); aps={}; items=[]; region=None; pos=(0,0); mode='G01'; pol='D'; ap=None; op=None
 for n,shape,args in re.findall(r'%ADD(\d+)([^,*]+)(?:,([^*]*))?\*%',s):
  vals=tuple(float(x) for x in args.split('X')) if args else ()
  if shape=='RoundRect':
   rad=vals[0]; coords=sorted(zip(vals[1:9:2],vals[2:9:2])); vals=(rad,*sum(([x,y] for x,y in coords),[]),*vals[9:])
  aps[n]=(shape,vals)
 s=re.sub(r'%.*?%','',s,flags=re.S)
 for line in s.split('*'):
  line=line.strip()
  if not line or line.startswith('G04'):continue
  if line=='G36':region=[];continue
  if line=='G37':
   items.append(('region',tuple(region)));region=None;continue
  if line in ['G01','G02','G03']:mode=line;continue
  if line in ['G75','G74','M02']:continue
  if re.fullmatch(r'D\d+',line) and int(line[1:])>=10:ap=aps[line[1:]];continue
  if line.startswith(('G01','G02','G03')):mode=line[:3];line=line[3:]
  fields=dict(re.findall(r'([XYIJD])([+-]?\d+)',line))
  if not fields:raise ValueError((p,line))
  end=(int(fields.get('X',pos[0])),int(fields.get('Y',pos[1])))
  op=fields.get('D',op)
  if op=='03':items.append(('flash',ap,end))
  elif op=='01':
   geom=(mode,pos,end,int(fields.get('I',0)),int(fields.get('J',0)))
   if mode=='G01' and region is None:geom=(mode,*sorted([pos,end]))
   if region is None:items.append(('draw',ap,geom))
   else:region.append(geom)
  elif op!='02':raise ValueError((p,line,op))
  pos=end
 return Counter(items)

if __name__=='__main__':
 src=Path('hardware/keyboard-interfacing-device/outputs/v1.4/v1.4_gerbers'); dst=Path('/tmp/final-gerber-compare')
 for p in sorted(src.glob('*.g*')):
  if p.suffix=='.gbrjob':continue
  a,b=parse(p),parse(dst/p.name)
  print(p.name, 'GEOMETRY MATCH' if a==b else 'DIFFERENCE', 'objects',sum(a.values()),sum(b.values()))
  if a!=b:
   for k,v in list((a-b).items())[:5]:print('ONLY ORDER FILE',v,str(k)[:400])
   for k,v in list((b-a).items())[:5]:print('ONLY FRESH FILE',v,str(k)[:400])
