#include "windows_store.h"
#include "win_canvas.h"
#include <cstdio>
using namespace relay;
bool exercise(){
    ArtCache cache;
    if(!cache.bytes||cache.length!=artwork::bytes)return false;
    auto check=[&](const Art& a,unsigned size){
        auto* image=cache.fetch(a);
        if(!image||image->GetWidth()!=size||image->GetHeight()!=size)return false;
        G::Color color;
        return image->GetPixel(int(size/2),int(size/2),&color)==G::Ok;
    };
    for(auto& m:artwork::marks)if(!check(m,64))return false;
    for(Id game:{league,valorant}){
        HBITMAP bitmap=cache.menuIcon(game,16);BITMAP info{};
        if(!bitmap||!GetObjectW(bitmap,sizeof(info),&info)||info.bmWidth!=16||
           info.bmHeight!=16||!DeleteObject(bitmap))return false;
    }
    int count=0;
    for(auto& c:artwork::characters){
        if(!check(c,80))return false;
        if(++count%50==0){printf("DECODED_%d\n",count);fflush(stdout);}
    }
    cache.release();
    for(const auto& slot:cache.slots)if(slot.id||slot.stream||slot.image)return false;
    if(!check(artwork::characters[0],80))return false;
    Art broken=artwork::marks[1];broken.id=98765;broken.offset=artwork::bytes;
    return cache.fetch(broken)==nullptr;
}
int main(){
    Gdiplus::GdiplusStartupInput in;ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&in,nullptr)!=Gdiplus::Ok)return 1;
    bool ok=exercise();
    Gdiplus::GdiplusShutdown(token);
    puts(ok?"TEST_PASSED":"TEST_FAIL_IMAGES");fflush(stdout);return ok?0:1;
}
