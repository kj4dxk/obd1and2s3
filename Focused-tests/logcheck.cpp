#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include "../Focused/LogStore.h"
int main(int argc,char** argv){
  cardlog::Store store(".");
  for(int i=2;i<argc;i++)assert(store.inspect(argv[i]));
  int mode=atoi(argv[1]);
  Dashboard previous{};
  bool restored=store.restore(previous);
  if(mode==0)assert(!restored);
  if(mode==1)assert(restored&&previous.saved()&&previous.sample[0].len==23);
  if(mode==20||mode==23){
    assert(restored&&previous.savedTicks==store.latest&&previous.used==4);
    for(int j=0;j<4;j++){
      auto &s=previous.sample[j];
      assert(s.len==mode&&s.v[RPM]==(44-j)*25&&s.raw[1]==18&&s.raw[2]==52);
    }
    assert(previous.stale(0));
    printf("PASS restored %d-byte log and four most recent RPM readings\n",mode);
    return 0;
  }
  cardlog::Record r{};
  for(int k=0;k<(mode==0?512:3);k++){
    r.n=mode==0&&k<256?20:23;
    r.ms=10000LL+k*1350;
    for(int i=0;i<23;i++)r.raw[i]=(k+i*31)&255;
    assert(store.append(r));
    if(!k){
      assert(!store.bookmark(r.ms-1));
      assert(store.bookmark(r.ms)==(r.n==20));
    }
  }
}

