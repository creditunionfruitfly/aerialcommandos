#pragma once
#include "game/saves.hpp"
#include "ui/canvas.hpp"
#include "ui/input.hpp"
#include "ui/options.hpp"
#include "features.hpp"
#include <array>
#include <optional>
#include <vector>

namespace ui {
enum class Page { none,title,campaign,confirm,free,range,chart,pause,options,sound,video,controls,bindings,help,credits,debrief,extras,missions,hangar };
enum class Action { no,close,submenu,back,backToTitle,locked,launch,checkpoint,resumeFree,savePosition,runway,approach,
                    newGame,continueGame,range,flyTo,waypoint,photo,mode,aircraft,difficulty,metric,hints,invert,slider,captions,
                    quality,msaa,scale,photoLight,steady,fov,comfort,restore,source,rebind,selectPoint,finish,reel,
                    startMission,advanceMission,equip,watchPass };
struct Row {
    Action action{};
    std::string label, value;
    int arg{};
    bool adjustable{};
    bool enabled() const {return action!=Action::locked;}
};
struct Command {
    Action action=Action::no;
    bool select{}, confirm{}, changed{}, graphics{};
    int argument{}, direction{};
};

class Menu {
    using Keys=engine::input::State;
    struct Frame {Page page; int selected;};
    std::vector<Frame> stack;
    std::vector<Row> rows;
    BindingMenu bindings;
    V2 lastPointer{-100,-100};
    std::optional<V2> finger,tapAt;
    float x=0,y=0,line=0,width=0;
    int first{}, visible{};
    bool flying{}, mission{}, sparring{};
    float noteTime{};
    std::string note;
    float mapX{},mapY{},mapSize{};
    std::string header, hint;

    static int cycle(int i,int by,int count) {return (i+by+count)%count;}
    static std::string toggle(bool b) {return b?"On":"Off";}
    static std::string percent(float n) {return integer(100*n)+"%";}
    void add(Action action,std::string name,std::string value={},int argument=0,bool adjustable=false) {
        rows.push_back({action,std::move(name),std::move(value),argument,adjustable});
    }
    void next(Page to,std::string name,std::string value={}) {add(Action::submenu,std::move(name),std::move(value),int(to));}
    void adjust(Action what,std::string name,std::string value,int index=0) {add(what,std::move(name),std::move(value),index,true);}
    void push(Page to) {
        stack.push_back({page,selected});
        rows.clear(); page=to; selected=first=0; note.clear(); bindings.note.clear();
    }
    Action back() {
        if(stack.empty()) {
            if(page==Page::title) return Action::no;
            return page==Page::debrief?Action::backToTitle:Action::close;
        }
        const auto f=stack.back(); stack.pop_back();
        rows.clear(); page=f.page; selected=f.selected; first=0; note.clear();
        return Action::no;
    }
    void message(std::string text) {noteTime=play_data::notice_s; note=std::move(text);}

    void populate(const ::game::Saves& saves,const engine::input::Actions& pilot);
    void change(const Row& row,int direction,Command& command,engine::input::Actions& pilot);
    void paintChart(Canvas& c,const sim::State& jet,glm::vec3 origin);
    int hit(V2 p) const;
    void arrange(const Layout& view);

  public:
    std::array<int,3> swatches{-1,-1,-1};
    photography::Panel photo;
    Options options;
    Page page=Page::title;
    int selected{}, destination{};
    int medals{},points{},added{},number=1;
    bool victory{},hasPass{},replayMission{};
    std::string outcome;
    void filmUnavailable() {message("This device couldn’t play the film.");}
    bool active() const {return page!=Page::none;}
    bool chart() const {return page==Page::chart;}
    void show(Page to,bool airborne=false,bool inMission=false,bool inRange=false) {
        page=to; rows.clear(); stack.clear(); selected=first=0; note.clear();
        flying=airborne; mission=inMission; sparring=inRange;
    }
    std::string_view selectedLabel() const {
        if(selected<0 || std::size_t(selected)>=rows.size()) return {};
        return rows[std::size_t(selected)].label;
    }
    std::string_view currentPage() const;
    std::string_view description() const {return hint;}
    void sampleAxes();
    bool hearing(engine::input::Actions& pilot) {return bindings.listening(pilot,options.invert);}
    Command step(const Keys& key,engine::input::Actions& pilot,const ::game::Saves& saves,const Layout& view);
    void draw(Canvas& c,engine::input::Actions& pilot,const ::game::Saves& saves,
              const sim::State& jet,glm::vec3 origin,bool blocked);
};
} // namespace ui
