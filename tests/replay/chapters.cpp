#include "game/bookmark.hpp"
#include "ui/route_label.hpp"

int main() {
    using game::CampaignAccess,game::LogEntry;
    using Phase=sim::outbound::Phase;
    constexpr CampaignAccess training{1,{false,true,true,true,true}};
    constexpr CampaignAccess shortTide{5,{false,true,false,true,true}};
    constexpr CampaignAccess full{5,{false,true,true,true,true}};
    static_assert(!training.extended(2)&&!training.includes(5)&&!training.includes(0));
    static_assert(!full.extended(1)&&full.extended(5)&&!full.includes(6));
    game::Logbook book;
    book.start(sim::Mode::easy,1);
    if(!training.resume(book)||training.entry(book,1)!=LogEntry::resume)return 1;
    book.medals[0]=3;
    book.medals[1]=3;
    book.select(3);
    if(training.resume(book)||training.entry(book,2)!=LogEntry::locked||
       training.entry(book,3)!=LogEntry::locked)return 2;
    if(shortTide.entry(book,2)!=LogEntry::replay||!shortTide.resume(book))return 3;

    // An unavailable approach must not silently replace a saved mid-route
    // pilot with a fresh departure. Re-enabling the flight recovers the slot.
    book.briefPending=false;
    book.section=int(Phase::sweep);
    book.station=1;
    if(!book.valid(15)||shortTide.resume(book)||shortTide.entry(book,3)!=LogEntry::locked)return 4;
    if(!full.resume(book)||full.entry(book,3)!=LogEntry::resume||book.station!=1||
       book.section!=int(Phase::sweep)||!book.valid(15))return 5;
    book.medals[2]=1;
    if(shortTide.entry(book,3)!=LogEntry::replay||shortTide.resume(book))return 6;
    // Short checkpoints with a nonzero beat are still valid in both editions.
    book.section=book.station=0;
    book.beat=1;
    if(!book.valid(15)||!shortTide.resume(book)||!full.resume(book)||training.resume(book))return 7;
    if(ui::routeLabel(2,Phase::tail,1)!="TAIL  2/4"||ui::routeLabel(3,Phase::arrived,0)!="CHANNEL"||
       ui::routeLabel(5,Phase::refillNorth,0)!="JUICE BOX")return 8;
    for(int n=2;n<=sim::campaign::last;++n) {
        for(int p=1;p<=int(Phase::deep);++p) {
            if(!sim::outbound::valid(n,p,0))continue;
            const int count=sim::outbound::stations(n,Phase(p));
            const auto label=ui::routeLabel(n,Phase(p),0);
            if(count>1&&ui::routeLabel(n,Phase(p),count-1)==label)return 10;
            if(label.empty()||label=="Departure"||label=="Route checkpoint"||label.ends_with("/0"))return 9;
        }
    }
    return 0;
}
