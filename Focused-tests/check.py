from pathlib import Path
from PIL import Image
import csv,sys
sys.path.insert(0,str(Path('../../OBD1and2').resolve()))
from g2500_aldl.decoder import DecoderConfig,decode_frame
for f in Path('.').glob('*.raw'):
 im=Image.new('RGB',(800,480))
 import array
 im.putdata([((v>>11)*255//31,((v>>5)&63)*255//63,(v&31)*255//31) for v in array.array('H',f.read_bytes())])
 im.save(f.with_suffix('.png'))
count=0
for line in csv.reader(open('values.csv')):
 n,k=map(int,line[:2])
 p=bytes((k+j*31)%256 for j in range(n))
 s=decode_frame(p,DecoderConfig(data_standard='a058' if n==20 else 'a179'))
 ref=[s.iac_steps,s.coolant_f,s.speed_mph,s.map_kpa,s.rpm,s.idle_rpm or 0,s.tps_percent,s.scaled_tps_percent or 0,(s.integrator-128)/1.28,(s.block_learn-128)/1.28,s.oxygen_voltage,bool(p[14]&64),s.oxygen_cross_count,s.battery_voltage,bool(p[14]&4),s.switch_voltage or 0,s.knock_count]
 for j,(a,b) in enumerate(zip(ref,map(float,line[2:]))):
  assert abs(a-b)<.0001,(n,k,j,a,b)
  count+=1
print('PASS',count,'sensor comparisons against GitHub decoder')
