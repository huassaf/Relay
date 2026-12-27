#pragma once
#include "design.h"
#include <windows.h>
#include <gdiplus.h>
namespace relay {
namespace G=Gdiplus;
inline G::Color rgb(C c){return G::Color(0xff000000u|c);}
inline COLORREF native(C c){return RGB(c>>16,(c>>8)&255,c&255);}
inline C fromNative(COLORREF c){return RGB(GetBValue(c),GetGValue(c),GetRValue(c));}
struct WinCanvas final:Canvas {
    G::Graphics g;
    G::FontFamily normal{L"Segoe UI"},bold{L"Segoe UI Semibold"};
    G::GraphicsState state{};
    WinCanvas(HDC dc,float scale):g(dc){
        g.SetPageUnit(G::UnitPixel);g.ScaleTransform(scale,scale);
        g.SetSmoothingMode(G::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(G::TextRenderingHintClearTypeGridFit);
        g.Clear(rgb(bg));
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
