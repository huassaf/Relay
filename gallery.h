#pragma once
#include "artwork.h"
#include <algorithm>
#include <string>
#include <vector>
#include <string_view>

namespace relay {
using Art=artwork::Entry;
inline const Art* portrait(std::uint32_t id){
    if(id<6)return nullptr;
    for(const auto& a:artwork::characters)if(a.id==id)return &a;
    return nullptr;
}
inline bool validIcon(std::uint32_t id){return id<6||portrait(id)!=nullptr;}
inline const wchar_t* iconTitle(std::uint32_t id){
    constexpr const wchar_t* names[]={L"Alpine",L"Twilight",L"Sunset",L"Glacier",L"Mist",L"Forest"};
    if(id<6)return names[id];
    auto a=portrait(id);return a?a->name:L"Original";
}
inline std::wstring searchKey(const std::wstring& text){
    std::wstring out;
    for(wchar_t c:text){
        if(c>=L'A'&&c<=L'Z')c+=L'a'-L'A';
        if((c>=L'a'&&c<=L'z')||(c>=L'0'&&c<=L'9'))out+=c;
    }
    return out;
}
struct Gallery {
    static constexpr int pageSize=16;
    struct Group {std::wstring query;int first=0;};
    Group groups[2]{};
    unsigned game=1;
    std::vector<const Art*> results;
    Group& current(){return groups[game-1];}
    const Group& current()const{return groups[game-1];}
    int pages()const{return (int(results.size())+pageSize-1)/pageSize;}
    int page()const{return current().first/pageSize;}
    const Art* slot(int i)const{
        int n=current().first+i;
        return i>=0&&i<pageSize&&n>=0&&n<int(results.size())?results[n]:nullptr;
    }
    void populate(){
        results.clear();
        auto q=searchKey(current().query);
        if(q.empty()&&current().query.find_first_not_of(L" \t\r\n")!=std::wstring::npos){
            current().first=0;return;
        }
        std::vector<const Art*> other;
        for(const auto& a:artwork::characters){
            if(a.game!=game)continue;
            std::wstring_view name(a.key);
            auto pos=name.find(q);
            if(pos==0)results.push_back(&a);
            else if(pos!=name.npos||(name==L"nunuwillump"&&std::wstring_view(L"nunuandwillump").find(q)!=name.npos))
                other.push_back(&a);
        }
        results.insert(results.end(),other.begin(),other.end());
        if(current().first>=int(results.size()))current().first=0;
    }
    void open(std::uint32_t existing,unsigned games){
        groups[0]={};groups[1]={};
        auto selected=portrait(existing);
        game=selected?selected->game:(games==2?2u:1u);populate();
        if(selected){
            auto where=std::find(results.begin(),results.end(),selected);
            if(where!=results.end())current().first=int(where-results.begin())/pageSize*pageSize;
        }
    }
    void group(unsigned n){
        if(n==1||n==2){game=n;populate();}
    }
    void search(const std::wstring& value){
        if(value==current().query)return;
        current().query=value;current().first=0;populate();
    }
    void turn(int delta){
        int n=pages();
        if(n>1)current().first=pageSize*((page()+delta+n)%n);
    }
};
}

