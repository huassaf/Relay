#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <cwctype>
#include <algorithm>
#include "gallery.h"

namespace relay {
using W=std::wstring;
using Bytes=std::vector<unsigned char>;
using Id=uint32_t;
using Time=uint64_t; // seconds since 1970, UTC
constexpr Id live=0, limit=50;
constexpr Id league=1,valorant=2,allGames=league|valorant;
constexpr Id maxTags=8,maxTagChars=24,maxCatalogBytes=32768;
inline constexpr const wchar_t* gameNames[]={L"League of Legends",L"VALORANT"};
struct Tags{
    Id games=0;
    std::vector<W> custom;
    bool any()const{return games||!custom.empty();}
    W joined()const{
        W out;
        for(const auto& t:custom){if(!out.empty())out+=L", ";out+=t;}
        return out;
    }
};
constexpr unsigned defaultAccent=0x71ebc2;
constexpr const wchar_t* regions[]={L"NA",L"EUW",L"EUNE",L"EU",L"Other"};
enum class Prompt : Id { unknown, login, mfa };
enum class Notice { none, signIn, verify, soon, due, invalid };
struct Key {
    uint32_t volume=0; uint64_t file=0;
    bool operator==(Key b)const{return volume==b.volume&&file==b.file;}
};
struct Account {
    Id id=0;
    Key key;
    W name;
    Id region=0, iconId=0;
    bool hidden=false;
    Prompt seen=Prompt::unknown;
    Time verified=0;
    Tags tags{};
};
struct Catalog {
    Id current=0, pending=0;
    Id theme=0, accent=defaultAccent;
    bool tray=true, detect=true;
    W launcher;
    std::vector<Account> items;
    const Account* get(Id n)const{
        for(auto& p:items) if(n==p.id)return &p;
        return nullptr;
    }
    Account* find(Id n){return const_cast<Account*>(get(n));}
};
inline Notice notice(const Account& p,Time now,bool healthy=true){
    if(!healthy)return Notice::invalid;
    if(p.seen==Prompt::mfa)return Notice::verify;
    if(p.seen==Prompt::login)return Notice::signIn;
    if(!p.verified||now<p.verified)return Notice::none;
    auto days=(now-p.verified)/86400;
    return days>=30?Notice::due:days>=27?Notice::soon:Notice::none;
}
inline W trim(W x){
    auto s=x.find_first_not_of(L" \r\n\t");
    if(s==W::npos)return {};
    return x.substr(s,x.find_last_not_of(L" \r\n\t")-s+1);
}
inline bool goodName(const W& x){
    if(x.empty()||trim(x)!=x||x.size()>30)return false;
    bool pair=false;
    for(uint32_t v:x){
        if(v<32||(v>=127&&v<160)||(v>=0x202a&&v<=0x202e)||(v>=0x2066&&v<=0x2069)
            ||v==0x2028||v==0x2029||v>65535)return false;
        if(pair && !(v>=0xdc00 && v<=0xdfff))return false;
        if(!pair && v>=0xdc00 && v<=0xdfff)return false;
        pair=v>=0xd800 && v<=0xdbff;
    }
    return !pair;
}
inline bool sameName(const W& a,const W& b){
    return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),
       [](wchar_t x,wchar_t y){return towlower(x)==towlower(y);});
}
inline Id gameBit(const W& text){
    for(int i=0;i<2;i++)if(sameName(text,gameNames[i]))return 1u<<i;
    return 0;
}
inline bool containsTag(const std::vector<W>& values,const W& tag){
    return std::any_of(values.begin(),values.end(),[&](const W& x){return sameName(x,tag);});
}
inline bool matchesTag(const Tags& tags,const W& filter){
    if(filter.empty())return true;
    Id bit=gameBit(filter);
    return bit?(tags.games&bit)!=0:containsTag(tags.custom,filter);
}
inline bool goodTag(const W& t){
    return t.size()<=maxTagChars&&goodName(t)&&t.find(L',')==W::npos&&!gameBit(t);
}
inline bool validTags(const Tags& tags){
    if((tags.games&~allGames)||tags.custom.size()>maxTags)return false;
    for(size_t i=0;i<tags.custom.size();++i){
        if(!goodTag(tags.custom[i]))return false;
        for(size_t n=0;n<i;++n)if(sameName(tags.custom[n],tags.custom[i]))return false;
    }
    return true;
}
enum class TagError {none,tooLong,tooMany,invalid};
// Build a candidate first so a validation error cannot lose an existing tag.
inline TagError parseTags(const W& raw,Id games,Tags& out){
    if(games&~allGames)return TagError::invalid;
    Tags parsed;parsed.games=games;
    size_t start=0;
    for(;;){
        size_t end=raw.find(L',',start);
        W t=trim(raw.substr(start,end-start));
        if(!t.empty()){
            if(Id bit=gameBit(t))parsed.games|=bit;
            else if(!containsTag(parsed.custom,t)){
                if(t.size()>maxTagChars)return TagError::tooLong;
                if(!goodTag(t))return TagError::invalid;
                if(parsed.custom.size()==maxTags)return TagError::tooMany;
                parsed.custom.push_back(std::move(t));
            }
        }
        if(end==W::npos)break;
        start=end+1;
    }
    out=std::move(parsed);
    return TagError::none;
}
inline bool unique(const Catalog& c,const W& n,Id except=0){
    for(auto& p:c.items)if(p.id!=except&&sameName(p.name,n))return false;
    return true;
}
inline bool valid(const Catalog& c){
    if(c.theme>2||c.accent>0xffffff||c.launcher.size()>1024||c.items.size()>limit)return false;
    if(c.launcher.find(wchar_t(0))!=W::npos)return false;
    if(c.items.empty())return !c.pending&&!c.current;
    auto cur=c.get(c.current);
    if(!cur||cur->hidden)return false;
    if(c.pending&&(!c.get(c.pending)||c.get(c.pending)->hidden||c.pending==c.current))return false;
    for(auto& a:c.items){
        if(!a.id||a.id>999999||!a.key.file||!goodName(a.name)||a.region>=5||!validIcon(a.iconId)
          ||Id(a.seen)>2||a.verified>32503680000ULL||!validTags(a.tags))return false;
        for(auto& b:c.items)if(&a!=&b && (a.id==b.id||a.key==b.key||sameName(a.name,b.name)))return false;
    }
    return true;
}

// Self-delimiting, little-endian UTF-16 catalog. CRC detects accidental damage.
inline Id crc(const Bytes& b,size_t n){
    Id c=~0u;
    for(size_t i=0;i<n;i++){
        c^=b[i];for(int j=0;j<8;j++)c=(c>>1)^((c&1)?0xedb88320u:0u);
    }
    return ~c;
}
constexpr Id originalCatalog=0x31594c52,taggedCatalog=0x32594c52,portraitCatalog=0x33594c52;
inline Bytes encode(const Catalog& c){
    Bytes b;
    auto put=[&](uint64_t x,int n=4){for(int i=0;i<n;++i)b.push_back((x>>(8*i))&255);};
    auto str=[&](const W& x){put(x.size());for(wchar_t ch:x)put(ch,2);};
    // Write the oldest format that represents this set of profiles.
    bool tagged=std::any_of(c.items.begin(),c.items.end(),[](const Account& a){return a.tags.any();});
    bool usesArt=std::any_of(c.items.begin(),c.items.end(),[](const Account& a){return a.iconId>=6;});
    put(usesArt?portraitCatalog:tagged?taggedCatalog:originalCatalog);put(c.current);put(c.pending);put(c.theme);put(c.accent);
    put(c.tray);put(c.detect);str(c.launcher);put(c.items.size());
    for(auto& a:c.items){
        put(a.id);put(a.key.volume);put(a.key.file,8);str(a.name);
        put(a.region);put(a.iconId);put(a.hidden);put(Id(a.seen));put(a.verified,8);
        if(tagged||usesArt){
            put(a.tags.games);put(a.tags.custom.size());
            for(const auto& tag:a.tags.custom)str(tag);
        }
    }
    put(crc(b,b.size()));return b;
}
inline bool decode(const Bytes& b,Catalog& out){
    if(b.size()<40||b.size()>maxCatalogBytes)return false;
    Catalog c; size_t pos=0;bool good=true;
    auto read=[&](int n=4)->uint64_t{
        if(pos+n>b.size()){good=false;return 0;}
        uint64_t x=0;for(int i=0;i<n;i++)x|=uint64_t(b[pos++])<<(i*8);return x;
    };
    auto bit=[&](){auto n=read();if(n>1)good=false;return n==1;};
    auto str=[&](unsigned max){
        W s; auto n=read();if(n>max){good=false;return s;}
        for(size_t i=0;i<n;i++)s+=wchar_t(read(2));
        return s;
    };
    auto format=read();
    if(format!=originalCatalog&&format!=taggedCatalog&&format!=portraitCatalog)return false;
    c.current=Id(read());c.pending=Id(read());c.theme=Id(read());c.accent=Id(read());
    c.tray=bit();c.detect=bit();c.launcher=str(1024);auto count=read();
    if(count>limit||!good)return false;
    for(size_t i=0;i<count;i++){
        Account a; a.id=Id(read());a.key.volume=Id(read());a.key.file=read(8);
        a.name=str(30);a.region=Id(read());a.iconId=Id(read());a.hidden=bit();
        a.seen=Prompt(read());a.verified=read(8);
        if(format!=portraitCatalog&&a.iconId>=6)return false;
        if(format!=originalCatalog){
            a.tags.games=Id(read());auto size=read();
            if(!good||size>maxTags)return false;
            for(size_t j=0;j<size;++j)a.tags.custom.push_back(str(maxTagChars));
        }
        c.items.push_back(a);
    }
    if(!good||pos+4!=b.size()||read()!=crc(b,b.size()-4)||!valid(c))return false;
    out=std::move(c);return true;
}
enum class Kind {missing, directory, unsafe};
struct Info {
    Kind kind=Kind::missing;Key key;
    bool is(Key expected)const{return kind==Kind::directory&&key==expected;}
    bool absent()const{return kind==Kind::missing;}
};
enum class Result {ok, busy, scanError, wrongFolder, blocked, metadata, invalid, recovery};
struct Store {
    virtual Info inspect(Id slot)=0;
    virtual Result quiet()=0;
    virtual bool create(Id slot)=0;
    virtual bool move(Id from,Id to,Key expected)=0;
    virtual bool commit(const Catalog& c)=0;
    virtual ~Store()=default;
};
struct Engine {
    Store& s;Catalog c;
    explicit Engine(Store& st):s(st){}
    Result write(Catalog next){
        if(!valid(next))return Result::invalid;
        if(!s.commit(next))return Result::metadata;
        c=std::move(next);return Result::ok;
    }
    bool healthy(Id n){
        auto* a=c.get(n);
        return a&&s.inspect(n==c.current?live:n).is(a->key)&&(n!=c.current||s.inspect(n).absent());
    }
    Result rename(Id from,Id to,Key key){
        Result q=s.quiet();if(q!=Result::ok)return q;
        if(!s.inspect(from).is(key)||!s.inspect(to).absent())return Result::wrongFolder;
        if(!s.move(from,to,key))return Result::blocked;
        if(!s.inspect(to).is(key)||!s.inspect(from).absent())return Result::wrongFolder;
        return Result::ok;
    }
    // A journal is part of the same atomic catalog. Resume only unambiguous
    // states: before either move, in the gap, or after both moves.
    Result recover(){
        if(!c.pending)return Result::ok;
        if(!valid(c))return Result::recovery;
        auto a=*c.get(c.current), b=*c.get(c.pending);
        auto front=s.inspect(live),old=s.inspect(a.id),dest=s.inspect(b.id);
        Catalog next=c;next.pending=0;
        if(front.is(a.key)&&old.absent()&&dest.is(b.key))return write(next);
        if(front.is(b.key)&&old.is(a.key)&&dest.absent()){
            next.current=b.id;return write(next);
        }
        if(front.absent()&&old.is(a.key)&&dest.is(b.key)){
            auto r=rename(a.id,live,a.key);if(r!=Result::ok)return r;
            return write(next);
        }
        return Result::recovery;
    }
    Result select(Id n){
        if(c.pending)return Result::recovery;
        if(!c.get(n)||c.get(n)->hidden)return Result::invalid;
        if(!healthy(c.current)||!healthy(n))return Result::wrongFolder;
        if(n==c.current)return Result::ok;
        auto q=s.quiet();if(q!=Result::ok)return q;
        auto old=*c.get(c.current),dest=*c.get(n);
        Catalog journal=c;journal.pending=n;
        auto r=write(journal);if(r!=Result::ok)return r;
        r=rename(live,old.id,old.key);
        if(r==Result::ok)r=rename(n,live,dest.key);
        auto recovered=recover();
        if(recovered!=Result::ok)return Result::recovery;
        if(r!=Result::ok)return r;
        return c.current==n?Result::ok:Result::wrongFolder;
    }
    // Names are labels only. No user-entered string is a folder name.
    Result addAccount(Account a,Id& added){
        added=0;
        if(c.pending)return Result::recovery;
        if(c.items.size()>=limit||!goodName(a.name)||!unique(c,a.name)||a.region>=5||!validIcon(a.iconId)||!validTags(a.tags))
            return Result::invalid;
        auto q=s.quiet();if(q!=Result::ok)return q;
        if(c.current&&!healthy(c.current))return Result::wrongFolder;
        Id n=1;
        for(;n<1000;n++){
            if(c.get(n))continue;
            auto info=s.inspect(n);
            if(info.absent())break;
            if(info.kind==Kind::unsafe)return Result::wrongFolder;
        }
        if(n>=1000)return Result::blocked;
        Id dest=c.current?n:live;
        if(s.inspect(dest).absent()&&!s.create(dest))return Result::blocked;
        auto d=s.inspect(dest);
        if(d.kind!=Kind::directory||!d.key.file)return Result::wrongFolder;
        a.key=d.key;a.id=n;a.hidden=false;
        Catalog next=c; next.items.push_back(a);
        if(!c.current)next.current=n;
        auto r=write(next);if(r==Result::ok)added=n;
        return r;
    }
};
inline bool riotProcess(W name){
    for(auto& ch:name)ch=wchar_t(towlower(ch));
    for(auto prefix:{L"riotclient",L"riot client",L"leagueclient",L"league of legends",
        L"valorant",L"lor.exe",L"lorclient",L"legendsofruneterra",L"legends of runeterra",
        L"2xko", L"teamfighttactics",L"teamfight tactics",L"riotgamespatcher",L"riotcrashhandler"})
        if(name.rfind(prefix,0)==0)return true;
    return false;
}
struct WaitGate {
    int clear=0;
    bool waiting=false;
    bool consume(Result r){
        if(r!=Result::ok){clear=0;waiting=r==Result::busy;return false;}
        if(waiting&&++clear<2)return false;
        waiting=false;return true;
    }
    void cancel(){clear=0;waiting=false;}
};
}
