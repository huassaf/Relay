#pragma once
#include "design.h"
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cstring>
namespace relay {
namespace G=Gdiplus;
inline G::Color rgb(C c){return G::Color(0xff000000u|c);}
inline COLORREF native(C c){return RGB(c>>16,(c>>8)&255,c&255);}
inline C fromNative(COLORREF c){return RGB(GetBValue(c),GetGValue(c),GetRValue(c));}
// Decode only the small set of thumbnails currently in use. GDI+ needs
// each stream to stay alive until the corresponding bitmap is destroyed.
struct ArtCache {
    struct Slot {
        Id id=0;
        IStream* stream=nullptr;
        G::Bitmap* image=nullptr;
        void clear(){
            delete image;image=nullptr;
            if(stream)stream->Release();
            stream=nullptr;id=0;
        }
        ~Slot(){clear();}
    };
    Slot slots[28];
    unsigned cursor=0;
    const unsigned char* bytes=nullptr;
    unsigned length=0;
    ArtCache(){
        auto module=GetModuleHandleW(nullptr);
        HRSRC r=FindResourceW(module,MAKEINTRESOURCEW(102),RT_RCDATA);
        if(!r)return;
        auto size=SizeofResource(module,r);if(size!=artwork::bytes)return;
        HGLOBAL data=LoadResource(module,r);if(!data)return;
        bytes=static_cast<const unsigned char*>(LockResource(data));length=size;
    }
    void release(){
        for(auto& slot:slots)slot.clear();
        cursor=0;
    }
    ArtCache(const ArtCache&)=delete;
    ArtCache& operator=(const ArtCache&)=delete;
    G::Bitmap* fetch(const Art& a){
        for(auto& s:slots)if(s.id==a.id)return s.image;
        if(!bytes||a.offset>length||!a.length||a.length>length-a.offset)return nullptr;
        Slot& s=slots[cursor++%28];s.clear();
        HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,a.length);
        if(!mem)return nullptr;
        auto out=GlobalLock(mem);if(!out){GlobalFree(mem);return nullptr;}
        std::memcpy(out,bytes+a.offset,a.length);GlobalUnlock(mem);
        if(FAILED(CreateStreamOnHGlobal(mem,TRUE,&s.stream))){GlobalFree(mem);return nullptr;}
        s.image=G::Bitmap::FromStream(s.stream);
        if(!s.image||s.image->GetLastStatus()!=G::Ok||!s.image->GetWidth()||
           s.image->GetWidth()!=s.image->GetHeight()||s.image->GetWidth()>128){
            s.clear();return nullptr;
        }
        s.id=a.id;return s.image;
    }
    HBITMAP menuIcon(Id game,int size){
        auto c=GetSysColor(COLOR_MENU);
        bool light=luminance(fromNative(c))>.45;
        G::Bitmap* image=fetch(artwork::marks[(game==valorant?1:0)+(light?2:0)]);
        if(!image)return nullptr;
        G::Bitmap small(size,size,PixelFormat32bppPARGB);
        {
            G::Graphics graphics(&small);graphics.Clear(G::Color(0,0,0,0));
            graphics.SetInterpolationMode(G::InterpolationModeHighQualityBicubic);
            if(graphics.DrawImage(image,0,0,size,size)!=G::Ok)return nullptr;
        }
        HBITMAP result=nullptr;
        return small.GetHBITMAP(G::Color(0,0,0,0),&result)==G::Ok?result:nullptr;
    }
};
struct WinCanvas final:Canvas {
    ArtCache& cache;
    G::Graphics g;
    G::FontFamily normal{L"Segoe UI"},bold{L"Segoe UI Semibold"};
    G::GraphicsState state{};
    WinCanvas(HDC dc,float scale,ArtCache& assets):cache(assets),g(dc){
        g.SetPageUnit(G::UnitPixel);g.ScaleTransform(scale,scale);
        g.SetSmoothingMode(G::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(G::TextRenderingHintClearTypeGridFit);
        g.Clear(rgb(bg));
    }
    bool image(const Art& a,int x,int y,int size)override{
        auto* img=cache.fetch(a);if(!img)return false;
        auto interpolation=g.GetInterpolationMode();
        auto offsets=g.GetPixelOffsetMode();
        g.SetInterpolationMode(G::InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(G::PixelOffsetModeHalf);
        G::ImageAttributes attr;attr.SetWrapMode(G::WrapModeTileFlipXY);
        auto status=g.DrawImage(img,G::Rect(x,y,size,size),0,0,int(img->GetWidth()),int(img->GetHeight()),G::UnitPixel,&attr);
        g.SetPixelOffsetMode(offsets);g.SetInterpolationMode(interpolation);
        return status==G::Ok;
    }
    static void rounded(G::GraphicsPath& p,float x,float y,float w,float h,float r){
        if(r<=0){p.AddRectangle(G::RectF(x,y,w,h));return;}
        float d=std::min({2*r,w,h});
        p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);
        p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();
    }
    void box(float x,float y,float w,float h,float r,C f,C b=none)override{
        G::GraphicsPath p;rounded(p,x,y,w,h,r);
        if(f!=none){G::SolidBrush brush(rgb(f));g.FillPath(&brush,&p);}
        if(b!=none){G::Pen pen(rgb(b),1);g.DrawPath(&pen,&p);}
    }
    void clip(float x,float y,float w,float h,float r)override{
        G::GraphicsPath p;rounded(p,x,y,w,h,r);state=g.Save();g.SetClip(&p);
    }
    void unclip()override{g.Restore(state);}
    void grad(float x,float y,float w,float h,C a,C b)override{
        G::LinearGradientBrush brush(G::PointF(x,y),G::PointF(x,y+h),rgb(a),rgb(b));
        g.FillRectangle(&brush,x,y,w,h);
    }
    void path(Path pts,C c,float w=0)override{
        G::PointF p[32];int n=0;
        for(auto q:pts){if(n==32)return;p[n++]=G::PointF(q.x,q.y);}
        if(w>0){
            G::Pen pen(rgb(c),w);pen.SetLineJoin(G::LineJoinRound);
            pen.SetLineCap(G::LineCapRound,G::LineCapRound,G::DashCapRound);
            g.DrawLines(&pen,p,n);
        }else{G::SolidBrush brush(rgb(c));g.FillPolygon(&brush,p,n);}
    }
    void disk(float x,float y,float r,C c)override{
        G::SolidBrush brush(rgb(c));g.FillEllipse(&brush,x-r,y-r,2*r,2*r);
    }
    int textWidth(const W& text,int size,bool strong)override{
        auto* fam=strong&&bold.IsAvailable()?&bold:&normal;
        G::Font font(fam->IsAvailable()?fam:G::FontFamily::GenericSansSerif(),float(size),
            strong&&!bold.IsAvailable()?G::FontStyleBold:G::FontStyleRegular,G::UnitPixel);
        G::RectF bounds;
        if(g.MeasureString(text.c_str(),int(text.size()),&font,G::PointF(0,0),&bounds)!=G::Ok)
            return Canvas::textWidth(text,size,strong);
        return int(std::ceil(bounds.Width));
    }
    void label(int x,int cy,int w,const W& text,int size,bool strong,C color,bool center=false)override{
        auto* fam=strong&&bold.IsAvailable()?&bold:&normal;
        G::Font font(fam->IsAvailable()?fam:G::FontFamily::GenericSansSerif(),float(size),
            strong&&!bold.IsAvailable()?G::FontStyleBold:G::FontStyleRegular,G::UnitPixel);
        G::SolidBrush ink(rgb(color));G::StringFormat fmt;
        fmt.SetFormatFlags(G::StringFormatFlagsNoWrap|G::StringFormatFlagsNoFitBlackBox);
        fmt.SetAlignment(center?G::StringAlignmentCenter:G::StringAlignmentNear);
        fmt.SetLineAlignment(G::StringAlignmentCenter);fmt.SetTrimming(G::StringTrimmingEllipsisCharacter);
        G::RectF rect(float(x),float(cy-size),float(w),float(2*size));
        g.DrawString(text.c_str(),int(text.size()),&font,rect,&fmt,&ink);
    }
};
}
