#include "menu.hpp"
#include "ui/deck.hpp"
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
// The same three textures go on the plane and into the paint samples.
// Keep the stock and still-locked slots legible in the smallest layout.
void paintSamples(Canvas& c,V2 start,float width,const std::array<int,3>& swatches,
                  const std::vector<Row>& rows,int selected) {
    constexpr std::array names{"CAMOUFLAGE","NOSE ART","CALL SIGN"};
    const auto top=start.y+32;
    const float gap=10,panel=(width-2*gap)/3;
    const float height=(panel-12)*.5f;
    c.label("FLIGHT LINE",start.x,start.y,14,aqua,Canvas::Align::left,1.6f);
    c.right("ALL THREE JETS",start.x+width,start.y,13,fog,1);
    for(std::size_t i=0;i<names.size();++i) {
        const bool active=selected==int(i),available=rows[i].enabled();
        const auto rim=active?amber:available?aqua:ash;
        const float left=start.x+float(i)*(panel+gap),center=left+panel*.5f;
        c.rect(left,top,panel,height+45,fade(deep,.95f),4);
        c.rect(left,top,panel,active?4.f:2.f,rim);
        if(swatches[i]>=0) {
            // Preserve the square camouflage texels by taking a half-height crop.
            const auto uv=i==0?glm::vec4(0,.25f,1,.5f):glm::vec4(0,0,1,1);
            c.image(unsigned(swatches[i]),left+6,top+10,panel-12,height,Color(1),uv);
        } else {
            const auto mid=top+height*.5f+10;
            if(available) {
                c.line({center-30,mid-12},{center+30,mid-12},1,ash);
                c.line({center-30,mid+12},{center+30,mid+12},1,ash);
                c.centerText("FACTORY",center,mid-9,13,fog,1);
            } else {
                c.ring({center,mid-12},5,2,fog,16);
                c.rect(center-8,mid-12,16,11,fog,2);
                c.rect(center-1,mid-9,2,5,ink);
                c.centerText("LOCKED",center,mid+3,12,fog,1);
            }
        }
        c.centerText(names[i],center,top+height+19,13,active?amber:available?white:fog,1);
    }
}
std::string trimLine(std::string s,std::size_t limit) {
    if (s.size()>limit) return s.substr(0,limit-2)+"..";
    return s;
}
void manual(Canvas& c,float x,float y,float breadth) {
    c.right("KEYBOARD DEFAULTS",x+breadth,y,14,fog,1);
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

void titleScreen(Canvas& c,int selected,const ::game::Saves& saves,bool captions,bool blocked) {
    const Deck layout(c,features::range);
    const float logo=display::deck_width*layout.scale;
    shade(c,0,std::max(c.w*.57f,logo*1.1f),.64f,0);
    c.image(c.art.command,layout.left,layout.top+display::deck_origin.z*layout.scale,logo,logo*5/12);
    const auto draw=[&](Deck::Cell area,glm::vec4 uv) {
        c.image(c.art.deck,area.x,area.y,area.w,area.h,Color(1),uv);
    };
    for(int row=0;row<layout.count();++row) {
        auto area=layout.button(row);
        if(row==0 && !features::campaign) {
            area.h=display::deck_locked*layout.scale;
            area.y+=(display::deck_ribbon-display::deck_locked)*.5f*layout.scale;
        }
        draw(area,layout.print(row,row==selected,features::campaign,::game::chapters.resume(saves.pilot)));
    }
    draw(layout.place(Deck::offline),Deck::uv(Deck::offline));

    const float left=layout.left+display::deck_options.x*layout.scale;
    if(blocked)c.label("Press a key or click to hear the title theme",left,c.h-86,15,white,Canvas::Align::left,0,true);
    else if(captions)c.label("[Main title music]",left,c.h-85,14,fog,Canvas::Align::left,0,true);
    const auto hint=[&](float x,std::string_view key,std::string_view action) {
        c.rect(x,c.h-52,74,26,white,4);
        c.centerText(key,x+37,c.h-50,15,ink,1);
        c.label(action,x+83,c.h-50,15,white,Canvas::Align::left,0,true);
    };
    hint(left,"SPACE","Quick flight");
    hint(left+183,"ENTER","Select");
    const auto build=std::string(GAME_COMMIT).substr(0,8);
    const auto warning=saves.warning();
    const auto message=warning.empty()?(saves.notice>0?saves.note:"FORT LOOFAH     /     "+build):std::string(warning);
    // The orange throttle catches the light directly behind the build number.
    constexpr auto plate=display::deck_build;
    if(saves.notice<=0||!warning.empty())c.rect(c.w-left-plate.x+10,c.h-52,plate.x,plate.y,fade(ink,plate.z),4);
    c.right(message,c.w-left,c.h-48,13,warning.empty()?fog:amber,warning.empty()?1.f:0.f,true);
}
}

void Menu::arrange(const Layout& view) {
    const bool tall=page==Page::video || page==Page::bindings;
    x=std::clamp(view.w*.055f,34.f,110.f);
    width=std::clamp(view.w*.43f,405.f,565.f);
    y=158.f;
    line=tall?42.f:49.f;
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
    const auto clearance=display::menu_hint_bottom+display::menu_hint_gap;
    const int room=std::max(2,int((view.h-y-clearance)/line));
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
    const bool title=page==Page::title;
    const float sw=c.w, sh=c.h;
    if(!flying) {
#ifdef CAPY_TITLE_SCENE
        const float aspect=16.f/9;
        const float imageWidth=std::max(sw,sh*aspect), imageHeight=imageWidth/aspect;
        // Keep Commando's eye in the open on narrow windows.
        constexpr auto frame=display::deck_frame;
        const float left=title?std::min(0.f,std::max((sw-imageWidth)*frame.x,sw*frame.y-imageWidth*frame.z)):(sw-imageWidth)*.90f;
        c.image(c.art.title,left,(sh-imageHeight)*.45f,imageWidth,imageHeight);
#endif
    }
    if(title)return titleScreen(c,selected,saves,options.captions,blocked);
    arrange(c);
    {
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
        if(page==Page::hangar)paintSamples(c,{x,y+line*float(visible)+79},width,swatches,rows,selected);
        if(page==Page::debrief&&!sparring) {
            const auto chapter=std::string(sim::campaign::name(number).label);
            c.label(chapter+"    /    "+std::to_string(points)+" POINTS",x,151,17,amber);
            constexpr std::array badges{"FINISH","CLEAN RUN","HIDDEN DUCK"};
            constexpr std::array rewards{"Camouflage","Nose art","Call sign"};
            for (int i=0;i<3;++i) {
                const float cx=x+width*(float(i)+.5f)/3;
                const bool earned=(medals&(1<<i))!=0;
                c.ring({cx,225},20,2,earned?amber:ash,32);
                c.centerText(earned?"+":"-",cx,203,27,earned?amber:ash);
                c.centerText(badges[std::size_t(i)],cx,258,13,earned?white:ash,1);
                if(features::act_one&&(added&(1<<i)))
                    c.centerText(rewards[std::size_t(i)],cx,281,14,aqua);
            }
        }
    }
    for(int i=0;i<visible;++i) {
        const int index=first+i;
        const auto& r=rows[std::size_t(index)];
        const float top=y+line*float(i);
        const bool focus=index==selected && r.enabled();
        constexpr float size=19.f;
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
        c.label(r.label,labelX,top+(line-4-size*1.34f)/2,size,fg,Canvas::Align::left,.3f);
        if(page==Page::missions&&index<::game::available&&r.enabled()) {
            const int bits=saves.pilot.medals[std::size_t(index)];
            c.right(r.value,x+width-111,top+(line-4-21)/2,15,focus?ink:aqua);
            for(int j=0;j<3;++j) {
                const V2 at(x+width-82+float(j)*29,top+(line-4)/2);
                const bool earned=bits&(1<<j);
                const Color edge=focus?ink:earned?amber:ash;
                c.ring(at,9,1.5f,edge,20);
                if(earned) {
                    c.line(at+V2(-4,0),at+V2(-1,3),2,edge);
                    c.line(at+V2(-1,3),at+V2(5,-4),2,edge);
                }
            }
        } else if(!r.value.empty()) {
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
    const auto& description=note.empty()?hint:note;
    c.label(description,x,std::min(sh-display::menu_hint_bottom,y+float(visible)*line+display::menu_hint_gap),16,note.empty()?fog:amber,Canvas::Align::left,0,false,width+8);
    c.rect(0,sh-51,sw,51,fade(ink,.91f));
    c.rect(0,sh-51,sw,1,fade(fog,.27f));
    c.label("ESC    Back      /      ENTER    Select      /      Arrows    Navigate",x,sh-36,15,white);
    const std::string build=std::string(GAME_COMMIT).substr(0,8);
    if(const auto warning=saves.warning();!warning.empty())
        c.right(warning,sw-x,sh-35,15,amber);
    else c.right(saves.notice>0?saves.note:"FORT LOOFAH     /     "+build,sw-x,sh-35,13,fog,1);
}
} // namespace ui
