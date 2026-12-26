#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>
#include "../src/album_store.h"
using namespace albums;
static const uint32_t FSZ=896u*1024u, SEC=4096u, MAX_IMG=65536u;
static const uint32_t FID[12]={20,21,22,23,24,25,26,27,28,29,30,31}, FSZ12[12]={1,65536,17,4096,513,1000,65536,2,257,8192,3333,1024};
static const uint32_t AID[11]={100,101,102,103,104,105,106,107,108,109,110}, ASZ[11]={65536,1,300,4096,777,9,4097,65535,50,2048,6};

struct Fake {
    std::vector<uint8_t> mem; uint32_t ops=0, failAt=0; bool cut=false;
    Fake(): mem(FSZ,0xffu) {}
    bool read(uint32_t off,void* p,uint32_t n) { if (off>FSZ || n>FSZ-off) return false; std::memcpy(p,mem.data()+off,n); return true; }
    bool write(uint32_t off,const void* p,uint32_t n) {
        if (cut) return false;
        const uint32_t k=++ops; const uint8_t* b=static_cast<const uint8_t*>(p);
        if (off>FSZ || n>FSZ-off) return false;
        for (uint32_t i=0;i<n;++i) if ((b[i] & static_cast<uint8_t>(~mem[off+i]))!=0) return false;
        if (failAt && k==failAt) { cut=true; return false; }
        std::memcpy(mem.data()+off,b,n); return true;
    }
    bool erase(uint32_t off,uint32_t n) {
        if (cut) return false;
        const uint32_t k=++ops;
        if (n==0 || off>FSZ || n>FSZ-off || ((off|n)&(SEC-1u))!=0) return false;
        if (failAt && k==failAt) { cut=true; return false; }
        std::memset(mem.data()+off,0xff,n); return true;
    }
};

static uint8_t pat(uint32_t id,uint32_t p) { return static_cast<uint8_t>((id*37u+p*13u+(p>>8)*7u)&0xffu); }
static void fillPat(std::vector<uint8_t>& b,uint32_t id) { for (uint32_t i=0;i<b.size();++i) b[i]=pat(id,i); }
static bool matches(Store<Fake>& s,int idx,uint32_t id,uint32_t sz) {
    std::vector<uint8_t> b(sz); if (!s.read(idx,0,b.data(),sz)) return false;
    for (uint32_t i=0;i<sz;++i) if (b[i]!=pat(id,i)) return false;
    return true;
}
static bool fits(Store<Fake>& s,const uint32_t* id,const uint32_t* sz,int n) {
    if (s.count()!=n) return false;
    for (int i=0;i<n;++i) if (!matches(s,i,id[i],sz[i])) return false;
    return true;
}
enum Kind { APPEND, REPLACE, REMOVE };
static bool apply(Store<Fake>& s,Kind k,int pos,uint32_t id,uint32_t sz) {
    if (k==REMOVE) return s.remove(pos);
    std::vector<uint8_t> b(sz); fillPat(b,id);
    return s.add(k==APPEND ? s.count() : pos,b.data(),sz);
}
static void makeBase(Fake& f,const uint32_t* id,const uint32_t* sz,int n) {
    Store<Fake> s(f); assert(s.begin());
    for (int i=0;i<n;++i) assert(apply(s,APPEND,0,id[i],sz[i]));
    assert(fits(s,id,sz,n));
}
static void crash(const Fake& base,Kind kind,int pos,uint32_t addId,uint32_t addSz,const uint32_t* oi,const uint32_t* os,int on,const uint32_t* ni,const uint32_t* ns,int nn) {
    Fake p=base; p.failAt=0; p.cut=false;
    { Store<Fake> s(p); assert(s.begin()); p.ops=0; assert(apply(s,kind,pos,addId,addSz)); }
    const uint32_t calls=p.ops; assert(calls>0);
    for (uint32_t k=1;k<=calls;++k) {
        Fake f=base; f.failAt=0; f.cut=false;
        { Store<Fake> s(f); assert(s.begin()); f.ops=0; f.failAt=k; assert(!apply(s,kind,pos,addId,addSz)); }
        assert(f.ops==k && f.cut); f.failAt=0; f.cut=false;
        Store<Fake> r(f); assert(r.begin()); assert(fits(r,oi,os,on) || fits(r,ni,ns,nn));
    }
}

int main() {
    Fake f; Store<Fake> s(f); assert(s.begin() && s.count()==0 && f.ops==0);
    uint8_t one=0x42; std::vector<uint8_t> big(MAX_IMG+1u,0x42u);
    assert(!s.read(0,0,&one,1) && !s.add(1,&one,1) && !s.add(0,&one,0));
    assert(!s.add(0,big.data(),MAX_IMG+1u) && !s.remove(0) && s.count()==0 && f.ops==0);
    Fake unk; std::fill(unk.mem.begin(),unk.mem.end(),0xA5u);
    { Store<Fake> u(unk); assert(!u.begin() && unk.ops==0); }
    for (int i=0;i<12;++i) assert(apply(s,APPEND,0,FID[i],FSZ12[i]));
    assert(fits(s,FID,FSZ12,12) && f.ops>0);
    uint32_t baseOps=f.ops; assert(!s.add(12,&one,1) && f.ops==baseOps); uint8_t part[3];
    assert(s.read(1,7,part,3) && part[0]==pat(FID[1],7) && part[1]==pat(FID[1],8) && part[2]==pat(FID[1],9));
    assert(!s.read(1,FSZ12[1]-1,part,2));
    { Store<Fake> r(f); assert(r.begin() && fits(r,FID,FSZ12,12)); }
    uint32_t ids[12], sz[12]; for (int i=0;i<12;++i) { ids[i]=FID[i]; sz[i]=FSZ12[i]; }
    const int ridx=5; assert(apply(s,REPLACE,ridx,77u,65536u));
    ids[ridx]=77u; sz[ridx]=65536u; assert(fits(s,ids,sz,12));
    { Store<Fake> r(f); assert(r.begin() && fits(r,ids,sz,12)); }
    const int didx=5; assert(apply(s,REMOVE,didx,0,0));
    for (int i=didx;i<11;++i) { ids[i]=ids[i+1]; sz[i]=sz[i+1]; }
    assert(fits(s,ids,sz,11));
    { Store<Fake> r(f); assert(r.begin() && fits(r,ids,sz,11)); }
    Fake appBase, fullBase; makeBase(appBase,AID,ASZ,11); makeBase(fullBase,FID,FSZ12,12);
    uint32_t aId[12], aSz[12], rId[12], rSz[12], dId[11], dSz[11];
    for (int i=0;i<12;++i) { aId[i]=i<11?AID[i]:88u; aSz[i]=i<11?ASZ[i]:65536u; }
    crash(appBase,APPEND,0,aId[11],aSz[11],AID,ASZ,11,aId,aSz,12);
    for (int i=0;i<12;++i) { rId[i]=(i==4?99u:FID[i]); rSz[i]=(i==4?65536u:FSZ12[i]); }
    crash(fullBase,REPLACE,4,rId[4],rSz[4],FID,FSZ12,12,rId,rSz,12);
    for (int i=0;i<11;++i) { dId[i]=FID[i<6?i:i+1]; dSz[i]=FSZ12[i<6?i:i+1]; }
    crash(fullBase,REMOVE,6,0,0,FID,FSZ12,12,dId,dSz,11);
    assert(s.select(3,30)&&s.move(3,1)&&s.index.selected==4);
    assert(!s.select(0,45)&&!s.move(0,-1));
    assert(!s.upload(4,100,[](void*,uint32_t){return false;},[](Photo){return true;}));
    Store<Fake> again(f);assert(again.begin()&&again.index.selected==4&&again.index.interval==30);
    assert(matches(again,4,ids[3],sz[3]));
    std::puts("PASS: storage bounds, replacement, deletion, order and interruption recovery");
    return 0;
}
