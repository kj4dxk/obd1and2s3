#pragma once
#include "AldlStream.h"
#include "LogSchema.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace cardlog {
struct Record {
  int64_t ms;
  uint8_t n,raw[23];
};
inline const char* header(int n){return n==20?header_a058:header_a179;}
inline int row(char* out,size_t size,const Record &v,int64_t tenths){
  Reading s{};s.decode(v.raw,v.n,0);
  const auto p=v.raw;
  int used=0;
  auto put=[&](const char *fmt,auto... args){
    if(used<0)return;
    int len=snprintf(out+used,size-used,fmt,args...);
    if(len<0||size_t(len)>=size-used)used=-1;else used+=len;
  };
  put("%lld.%d",(long long)(tenths/10),int(tenths%10));
  for(int i=0;i<v.n;i++)put("\t%d",p[i]);
  put("\t%d\t%d\t%.1f\t%d\t%.1f\t%d\t%.1f\t%d\t%.3f\t%.1f\t%d\t%d\t%d",
      p[1]*256+p[2],p[3],s.v[CT],p[5],s.v[MAP_KPA],p[7]*25,s.v[TPS],p[9],
      s.v[O2],s.v[VOLT],p[17],p[18],p[19]);
  if(v.n==23)put("\t%.1f\t%.1f\t%.1f",s.v[FP],s.v[IDLE],s.v[SCALED]);
  else put("%s","\t\t\t");
  const int regs[]={0,14,16,11,12,13};
  for(int i:regs)for(int j=0;j<8;j++)put("\t%d",(p[i]>>j)&1);
  put("%s","\r\n");
  return used;
}
// The desktop reader adds the Time column to the UTC-like filename.
// Use integer tenths throughout so repeated restarts cannot drift from rounding.
inline int64_t parseName(const char* name){
  if(strlen(name)!=23||name[8]!='_'||strcmp(name+15,"_LOG.txt"))return -1;
  int y,m,d,h,mi,s;
  if(sscanf(name,"%4d%2d%2d_%2d%2d%2d",&y,&m,&d,&h,&mi,&s)!=6||
     y<1970||y>9999||m<1||m>12||d<1||h<0||h>23||mi<0||mi>59||s<0||s>59)return -1;
  const int month[]={31,28,31,30,31,30,31,31,30,31,30,31};
  auto leaps=[](int a){return a/4-a/100+a/400;};
  int days=(y-1970)*365+leaps(y-1)-leaps(1969);
  for(int i=1;i<=m;i++){
    int length=month[i-1]+(i==2&&leaps(y)!=leaps(y-1));
    if(i<m)days+=length;else if(d>length)return -1;
  }
  return ((days+d-1)*86400LL+h*3600+mi*60+s)*10;
}
inline bool filename(char* dest,size_t size,int64_t ticks){
  time_t t=ticks/10;struct tm utc{};
#ifdef _WIN32
  if(gmtime_s(&utc,&t))return false;
#else
  if(!gmtime_r(&t,&utc))return false;
#endif
  return strftime(dest,size,"%Y%m%d_%H%M%S",&utc)==15;
}
inline bool durable(FILE *fp){
  if(fflush(fp))return false;
#ifdef _WIN32
  return _commit(_fileno(fp))==0;
#else
  return fsync(fileno(fp))==0;
#endif
}
inline FILE* create(const char *path){
  int flags=O_WRONLY|O_CREAT|O_EXCL;
#ifdef _WIN32
  flags|=O_BINARY;
#endif
  int fd=open(path,flags,0666);
  if(fd<0)return nullptr;
  FILE *f=fdopen(fd,"wb");if(!f)close(fd);
  return f;
}
struct Store {
  const char *folder;
  FILE *file=nullptr;
  int64_t latest=-1,origin=-1,base=0,segment=0;
  int length=0;
  int64_t lastMs=-1;
  char marks[144]{};
  bool bookmark(int64_t ms){
    if(!file || length!=20 || lastMs!=ms)return false;
    FILE* out=fopen(marks,"ab");
    if(!out)return false;
    bool ok=fprintf(out,"{\"label\":\"Road event\",\"elapsed_seconds\":%.1f}\n",(latest-segment)/10.)>0 && durable(out);
    return fclose(out)==0 && ok;
  }
  char buf[1024];
  explicit Store(const char* path):folder(path){}
  void closeLog(){if(file){fclose(file);file=nullptr;}}
  ~Store(){closeLog();}
  char source[128]{};
  int sourceLength=0;
  static bool parseRow(char *line,int n,int64_t &ticks,uint8_t *raw){
    if(*line<'0'||*line>'9')return false;
    int tabs=0;
    for(char* p=line;*p;p++)tabs+=*p=='\t';
    if(tabs!=64+n||!strchr(line,'\n'))return false;
    char *dot=nullptr;long sec=strtol(line,&dot,10);
    if(sec<0||sec>86400||*dot!='.'||dot[1]<'0'||dot[1]>'9'||dot[2]!='\t')return false;
    ticks=sec*10LL+dot[1]-'0';
    char *p=dot+3;
    for(int i=0;i<n;i++){
      if(*p<'0'||*p>'9')return false;
      char *next=nullptr;long v=strtol(p,&next,10);
      if(*next!='\t'||v<0||v>255)return false;
      raw[i]=uint8_t(v);p=next+1;
    }
    return true;
  }
  // Validate the RAW schema before using a file. The remaining columns are
  // recomputed from the payload so saved and live readings use the same decoder.
  int schema(FILE *f){
    if(!fgets(buf,sizeof buf,f))return 0;
    for(int n=20;n<=23;n+=3){
      const char *end=strstr(header(n),"\tSENSOR:");
      if(end&&!strncmp(header(n),buf,end-header(n)+8))return n;
    }
    return 0;
  }
  bool inspect(const char* name){
    int64_t start=parseName(name);if(start<0)return true;
    char path[128];snprintf(path,sizeof path,"%s/%s",folder,name);
    FILE *f=fopen(path,"rb");if(!f)return false;
    int n=schema(f);
    if(!n){bool ok=!ferror(f);fclose(f);return ok;}
    if(fseek(f,0,SEEK_END)){fclose(f);return false;}
    long end=ftell(f);
    if(end<0){fclose(f);return false;}
    // Search farther back if the last write was interrupted or contained noise.
    long span=1536;
    bool found=false,ok=true;
    do{
      long pos=end>span?end-span:0;
      if(fseek(f,pos,SEEK_SET)){ok=false;break;}
      if(pos)fgets(buf,sizeof buf,f);
      while(fgets(buf,sizeof buf,f)){
        int64_t ticks;uint8_t raw[23];
        if(!parseRow(buf,n,ticks,raw))continue;
        found=true;
        if(start+ticks>latest){
          latest=start+ticks;sourceLength=n;
          strcpy(source,path);
        }
      }
      if(ferror(f)){ok=false;break;}
      if(!pos)break;
      span=span>end/2?end:span*2;
    }while(!found);
    fclose(f);return ok;
  }
  bool restore(Dashboard &out){
    if(latest<0||!sourceLength)return false;
    FILE *f=fopen(source,"rb");if(!f)return false;
    const int64_t start=parseName(strrchr(source,'/')+1);
    bool ok=fseek(f,0,SEEK_END)==0;
    long end=ok?ftell(f):-1;
    if(end<0){fclose(f);return false;}
    long span=32768;
    int64_t last=-1;
    do{
      long pos=end>span?end-span:0;
      if(fseek(f,pos,SEEK_SET)){ok=false;break;}
      if(pos)fgets(buf,sizeof buf,f);
      out=Dashboard{};last=-1;
      while(fgets(buf,sizeof buf,f)){
        uint8_t raw[23];int64_t t;
        if(!parseRow(buf,sourceLength,t,raw)||t<last||start+t>latest)continue;
        if(out.used&&memcmp(out.sample[0].raw+1,raw+1,2))out=Dashboard{};
        out.add(raw,sourceLength,uint32_t(t*100));
        last=t;
      }
      if(ferror(f)){ok=false;break;}
      if(!pos||last>=0)break;
      span=span>end/2?end:span*2;
    }while(true);
    fclose(f);
    if(!ok||!out.used||last+start!=latest)return false;
    out.savedTicks=latest;
    return true;
  }
  bool beginSegment(int64_t ticks,int n){
    closeLog();
    char stem[20],path[128],meta[128];
    segment=ticks-ticks%10;
    for(int retry=0;retry<120;retry++){
      if(!filename(stem,sizeof stem,segment))return false;
      snprintf(path,sizeof path,"%s/%s_LOG.txt",folder,stem);
      snprintf(meta,sizeof meta,"%s/%s_LOG.meta.toml",folder,stem);
      struct stat st{};
      if(stat(path,&st)&&stat(meta,&st))break;
      // An interrupted boot can leave a header without a row.
      if(retry==119)return false;
      if(segment>=10&&segment<=ticks)segment-=10;
      else segment+=10;
    }
    FILE *m=create(meta);if(!m)return false;
    bool ok=fprintf(m,"format_version = 1\n[decoder]\ndata_standard = \"%s\"\ntps_min_voltage = 0.54\ntps_max_voltage = 4.6\n",n==20?"a058":"a179")>0&&durable(m);
    if(fclose(m)||!ok)return false;
    file=create(path);if(!file)return false;
    snprintf(marks,sizeof marks,"%s/%s_LOG.marks.jsonl",folder,stem);
    length=n;
    const char *hdr=header(n);
    return fwrite(hdr,1,strlen(hdr),file)==strlen(hdr);
  }
  bool append(const Record& r){
    if(r.n!=20&&r.n!=23)return false;
    if(origin<0){origin=r.ms;base=latest<0?0:latest+864000;}
    int64_t ticks=base+(r.ms-origin+50)/100;
    if(ticks<=latest)return false;
    if(!file||length!=r.n||ticks-segment>=864000){
      if(!beginSegment(ticks,r.n))return false;
      if(segment>ticks){base+=segment-ticks;ticks=segment;}
    }
    int bytes=row(buf,sizeof buf,r,ticks-segment);
    if(bytes<1||fwrite(buf,1,bytes,file)!=size_t(bytes)||!durable(file))return false;
    lastMs=r.ms;latest=ticks;return true;
  }
};
}


