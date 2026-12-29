#include "menu.hpp"
#include <array>
#include <cmath>

namespace ui {
namespace {
void shade(Canvas& c,float left,float right,float start,float end) {
    if(end>0)c.rect(left,0,right-left,c.h,fade(ink,end));
    c.image(c.art.gradient,left,0,right-left,c.h,fade(ink,(start-end)/(1-end)),{.002f,0,.996f,1});
}
void accent(Canvas& c,float x,float y,float width) {
    c.rect(x,y,width,.9f,fade(fog,.48f));
    c.rect(x,y-1,width*.15f,2,amber);
}
std::string trimLine(std::string s,std::size_t limit) {
    if (s.size()>limit) return s.substr(0,limit-2)+"..";
    return s;
}
void manual(Canvas& c,float x,float y,float breadth) {
    constexpr std::array labels{"FLIGHT", "CAMERA", "CARRIAGE", "RECOVERY"};
    constexpr std::array copy{
        "Shift adds power. X slows down. Pull S at 156 kt for take-off. W lowers the nose. A and D bank. Q and E steer.",
        "Z cycles chase, cockpit and pilot. Hold C and move the mouse to look around. P opens Photo mode. M shows the map in Free Flight.",
        "Hold Space to fire carrots. T selects a target. With a full lock press V, then hold Z to ride the carrot. G drops an orange. F fires flares.",
        "L moves the gear. B brakes. 1 and 2 move the flaps. 3 and 4 trim. Tap R to center. Hold R for one second to retry."};
    for(std::size_t i=0;i<copy.size();++i) {
        c.label(labels[i],x,y,14,amber,Canvas::Align::left,2);
        c.label(copy[i],x,y+24,16,white,Canvas::Align::left,0,false,breadth);
        y+=99;
    }
}
}

void Menu::arrange(const Layout& view) {
    const bool title=page==Page::title;
    const bool tall=page==Page::video || page==Page::bindings;
    x=std::clamp(view.w*.055f,34.f,110.f);
    width=title ? std::clamp(.302f*view.w,310.f,435.f) : std::clamp(view.w*.43f,405.f,565.f);
    y=title ? 293.f : 158.f;
    line=title ? 40.f : tall ? 42.f : 49.f;
    if(page==Page::help)y=512;
    if(page==Page::credits)y=532;
    if(page==Page::debrief&&!sparring)y=327;
    if(chart()) {
        mapSize=std::min(view.h-102.f,view.w*.555f);
        mapX=view.w-x*.58f-mapSize;
        mapY=(view.h-mapSize)*.5f;
        width=mapX-x-30;
        y=317;
    }
    const int room=std::max(2,int((view.h-y-100.f)/line));
    visible=std::min(room,int(rows.size()));
    first=std::clamp(first,std::max(0,selected-visible+1),selected);
    first=std::min(first,int(rows.size())-visible);
}
int Menu::hit(V2 p) const {
    if(p.x<x || p.x>x+width || p.y<y || p.y>=y+float(visible)*line)return -1;
    const int row=first+int((p.y-y)/line);
    return row>=0 && row<int(rows.size())?row:-1;
}

void Menu::paintChart(Canvas& c,const sim::State& jet,glm::vec3 origin) {
    const auto places=::world::places();
    c.rect(mapX-2,mapY-2,mapSize+4,mapSize+4,fade(fog,.5f));
    c.image(c.art.chart,mapX,mapY,mapSize,mapSize);
    for (int i=1;i<8;++i) {
        const float a=float(i)*mapSize/8;
        c.rect(mapX+a,mapY,1,mapSize,fade(fog,.17f));
        c.rect(mapX,mapY+a,mapSize,1,fade(fog,.17f));
    }
    c.label("N",mapX+mapSize-29,mapY+13,17,white,Canvas::Align::left,1,true);
    c.line({mapX+mapSize-22,mapY+34},{mapX+mapSize-22,mapY+58},1.5f,white);
    c.line({mapX+mapSize-22,mapY+34},{mapX+mapSize-27,mapY+44},2,white);
    const float scale=mapSize*100000/chart_settings::extent_m;
    c.rect(mapX+18,mapY+mapSize-20,scale,3,white);
    c.label("100 km",mapX+18,mapY+mapSize-43,14,white,Canvas::Align::left,0,true);
    const V2 corner{mapX,mapY};
    for(int i=0;i<int(places.size());++i) {
        const auto p=corner+mapSize*::world::mapUV(places[std::size_t(i)].position);
        c.disc(p,6,ink);
        if(i==0)c.rect(p.x-4,p.y-4,8,8,amber,0,.785f);
        else c.disc(p,3.5f,white);
    }
    const auto& point=places[std::size_t(destination)];
    const auto p=corner+mapSize*::world::mapUV(point.position);
    const auto here=jet.position+origin;
    const auto own=corner+mapSize*::world::mapUV(here);
    if(flying && own.x>=mapX && own.y>=mapY && own.x<mapX+mapSize && own.y<mapY+mapSize) {
        const V2 direction{std::sin(jet.heading),-std::cos(jet.heading)};
        const V2 wing{-direction.y,direction.x};
        c.line(own,p,1,fade(amber,.76f));
        c.line(own+9.f*direction,own-6.f*direction+wing*6.f,3,aqua);
        c.line(own+9.f*direction,own-6.f*direction-wing*6.f,3,aqua);
    }
    c.disc(p,5,amber); c.ring(p,12,2.3f,amber,36);
    c.label("FLIGHT PLAN",x,151,14,amber,Canvas::Align::left,2);
    c.label(point.name,x,180,width<340?22.f:27.f,white,Canvas::Align::left,0,false,width);
    const float km=glm::distance(glm::vec2(point.position.x,point.position.z),glm::vec2(here.x,here.z))*.001f;
    c.label(integer(km)+" km from "+(flying?"your jet":"Fort Loofah"),x,267,17,fog);
}

void Menu::draw(Canvas& c,engine::input::Actions& pilot,const ::game::Saves& saves,const sim::State& jet,glm::vec3 origin,bool blocked) {
    populate(saves,pilot);
    arrange(c);
    const bool title=page==Page::title;
    const float sw=c.w, sh=c.h;
    if(!flying) {
#ifdef CAPY_TITLE_SCENE
        const float aspect=16.f/9;
        const float imageWidth=std::max(sw,sh*aspect), imageHeight=imageWidth/aspect;
        c.image(c.art.title,(sw-imageWidth)*.90f,(sh-imageHeight)*.45f,imageWidth,imageHeight);
#endif
    }
    if (title) {
        shade(c,0,std::max(sw*.56f,x+width+110),.64f,0);
        const float logo=std::clamp(sw*.36f,376.f,498.f);
        c.image(c.art.command,x-14,44,logo,logo*5/12);
        c.label("F L I G H T    D E C K",x+3,y-31,13,fog,Canvas::Align::left,1.1f,true);
        accent(c,x+161,y-19,width-162);
    } else {
        c.rect(0,0,sw,sh,fade(ink,chart()?.91f:.59f));
        shade(c,0,std::min(sw,x+width+285.f),.90f,.04f);
        c.image(c.art.crest,x-3,20,57,42);
        c.label("CAPY    /    AERIAL COMMANDOS",x+64,34,13,fog,Canvas::Align::left,1.35f);
        c.label(header,x-2,65,38,white,Canvas::Align::left,1.5f);
        accent(c,x,128,width);
        if(page==Page::help) manual(c,x,150,width);
        if(page==Page::credits) {
            c.label("A FLIGHT OVER FLORIDA",x,165,20,amber,Canvas::Align::left,1);
            c.label("Original characters, aircraft and sets created in Blender. Built with RaySynapse. Type set in Noto Sans.",x,210,18,white,Canvas::Align::left,0,false,width);
            c.label("The main title theme comes from the owner. Dialogue, sound effects and score made with Sound by OpenAI.",x,309,18,white,Canvas::Align::left,0,false,width);
            c.label("Geography from USGS, NOAA and USDA. Flight dynamics based on published NASA research.",x,412,18,white,Canvas::Align::left,0,false,width);
        }
        if(page==Page::bindings&&bindings.source==BindingMenu::Source::joystick) {
            const float start=x+width+32, cell=(sw-start-20)/2;
            c.label("LIVE AXES",start,117,14,amber,Canvas::Align::left,1);
            int index=0;
            for(unsigned i=0;i<bindings.axes.size();++i)if(bindings.detected[i]) {
                const float sx=start+cell*float(index/16),sy=156+float(index%16)*29;
                const float range=(cell-60)*.5f, value=range*bindings.axes[i];
                c.label(integer(float(i+1)),sx,sy,14,fog);
                c.rect(sx+28,sy+9,range*2,3,ash);
                c.rect(sx+27+range,sy+2,2,16,fog);
                c.rect(sx+28+range+std::min(value,0.f),sy+7,std::abs(value),7,aqua);
                ++index;
            }
            if(!index)c.label("Move a stick or pedal",start,156,16,fog,Canvas::Align::left,0,false,cell*2);
        }
        if(chart())paintChart(c,jet,origin);
        if(page==Page::debrief&&!sparring) {
            c.label("WET FEET     /     "+std::to_string(points)+" POINTS",x,151,18,amber);
            constexpr std::array badges{"FINISH","CLEAN RUN","HIDDEN DUCK"};
            for (int i=0;i<3;++i) {
                const float cx=x+width*(float(i)+.5f)/3;
                const bool earned=(medals&(1<<i))!=0;
                c.ring({cx,225},20,2,earned?amber:ash,32);
                c.centerText(earned?"+":"-",cx,203,27,earned?amber:ash);
                c.centerText(badges[std::size_t(i)],cx,258,13,earned?white:ash,1);
            }
        }
    }
    for(int i=0;i<visible;++i) {
        const int index=first+i;
        const auto& r=rows[std::size_t(index)];
        const float top=y+line*float(i);
        const bool focus=index==selected && r.enabled();
        const float size=title?21.f:19.f;
        const Color fg=focus?ink:r.enabled()?white:ash;
        if(focus) {
            c.rect(x,top,width,line-4,amber,1);
            c.rect(x,top,5,line-4,white);
            c.line({x+15,top+line/2-8},{x+21,top+line/2-2},2.5f,ink);
            c.line({x+21,top+line/2-2},{x+15,top+line/2+4},2.5f,ink);
        } else {
            c.rect(x,top,width,line-4,fade(ink,r.enabled()?.65f:.62f),1);
            c.rect(x,top,2,line-4,fade(fog,r.enabled()?.48f:.15f));
        }
        const float labelX=x+(focus?33:17);
        c.label(r.label,labelX,top+(line-4-size*1.34f)/2,size,fg,Canvas::Align::left,title?.65f:.3f);
        if(!r.value.empty()) {
            const Color valueColor=focus?ink:r.enabled()?aqua:fog;
            const int available=int((width-(labelX-x)-float(r.label.size())*size*.54f-36)/9);
            auto value=trimLine(r.value,std::size_t(std::max(6,available)));
            if(r.adjustable && focus)value="<   "+value+"   >";
            c.right(value,x+width-16,top+(line-4-21)/2,15.5f,valueColor,.18f);
        } else if(r.action==Action::submenu) {
            c.right(">",x+width-17,top+(line-4-25)/2,18,focus?ink:fog);
        }
    }
    if(visible<int(rows.size())) {
        const float ratio=float(visible)/float(rows.size());
        c.rect(x+width+8,y,3,float(visible)*line-4,ash);
        c.rect(x+width+8,y+ratio*float(first)*line,3,ratio*float(visible)*line-4,amber);
    }
    if (title) {
        if (blocked)c.label("Press a key or click to hear the title theme",x,sh-86,15,white,Canvas::Align::left,0,true);
        else if(options.captions)c.label("[Main title music]",x,sh-85,14,fog,Canvas::Align::left,0,true);
    } else {
        const auto& description=note.empty()?hint:note;
        c.label(description,x,std::min(sh-109,y+float(visible)*line+9),16,note.empty()?fog:amber,Canvas::Align::left,0,false,width+8);
    }
    c.rect(0,sh-51,sw,51,fade(ink,.91f));
    c.rect(0,sh-51,sw,1,fade(fog,.27f));
    c.label(title?"SPACE    Quick flight      /      ENTER    Select":"ESC    Back      /      ENTER    Select      /      Arrows    Navigate",x,sh-36,15,white);
    const std::string build=std::string(GAME_COMMIT).substr(0,8);
    c.right(saves.notice>0?saves.note:"FORT LOOFAH     /     "+build,sw-x,sh-35,13,fog,1);
}
} // namespace ui
