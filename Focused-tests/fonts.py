from PIL import Image, ImageFont, ImageDraw
from pathlib import Path
import matplotlib,shutil
src=Path(matplotlib.get_data_path())/'fonts/ttf'
shutil.copyfile(src/'LICENSE_DEJAVU','Focused/LICENSE_DEJAVU.txt')
with open('Focused/Fonts.h','w') as out:
 print('#pragma once\nstruct Face {int height;const unsigned *offset;const unsigned char *alpha;};',file=out)
 for name,size,bold in [('small',14,0),('body',16,0),('label',15,1),('history',17,0),('big',21,1),('mid',18,1),('dialValue',29,1),('dialScale',13,0)]:
  f=ImageFont.truetype(str(src/('DejaVuSans'+('-Bold' if bold else '')+'.ttf')),size)
  h=size+2
  data=[];off=[0]
  for ch in list(map(chr,range(32,127)))+['°']:
   w=round(f.getlength(ch)); im=Image.new('L',(w,h))
   ImageDraw.Draw(im).text((0,round(size*.81)+1),ch,font=f,anchor='ls',fill=255)
   data+=list(im.tobytes());off.append(len(data))
  print('static const unsigned '+name+'Off[]={'+','.join(map(str,off))+'};',file=out)
  print('static const unsigned char '+name+'Ink[]={',file=out)
  for i in range(0,len(data),80):print(','.join(map(str,data[i:i+80]))+',',file=out)
  print('}; static const Face '+name+'={'+str(h)+','+name+'Off,'+name+'Ink};',file=out)
