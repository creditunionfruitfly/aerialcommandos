#include "menu.hpp"
#include "ui/deck.hpp"
#include "ui/route_label.hpp"
#include <algorithm>
#include <array>
#include <utility>

namespace ui {
std::string_view Menu::currentPage() const {
    static constexpr std::array pages{"none","title","campaign","confirm","free","range","map","pause",
                                      "options","sound","graphics","controls","bindings","help","credits","debrief","extras",
                                      "missions","hangar"};
    return pages[std::size_t(page)];
}

void Menu::populate(const ::game::Saves& saves,const engine::input::Actions& pilot) {
    rows.clear();
    header.clear(); hint.clear();
    const auto& p=saves.pilot;
    const bool canResume=::game::chapters.resume(p);
    const auto& o=options;
    const auto mode=[&] {adjust(Action::mode,"Flight model",o.controlName());};
    const auto aircraft=[&] {adjust(Action::aircraft,"Aircraft",Options::plane(o.aircraft));};
    const auto backRow=[&] {add(Action::back,"Back");};
    switch(page) {
        case Page::none: return;
        case Page::title:
            if(features::campaign) next(Page::campaign,"Campaign",canResume?"Continue":"");
            else add(Action::locked,"Campaign","In preparation");
            next(Page::free,"Free Flight");
            if(features::range) next(Page::range,"Practice Range");
            next(Page::options,"Options");
            next(Page::help,"Flight Manual");
            next(Page::extras,"Extras");
            add(Action::locked,"Squadron Ops","Offline");
            add(Action::locked,"Versus","Offline");
            break;
        case Page::extras:
            header="EXTRAS";
            hint="THE SCREENING ROOM";
            if(features::opening_film) add(Action::reel,"Bath Time’s Over","1:30");
            else add(Action::locked,"Bath Time’s Over","In production");
            next(Page::credits,"Credits");
            backRow();
            break;
        case Page::campaign:
            header="CAMPAIGN";
            hint="01   /   WET FEET     •     FORT LOOFAH";
            if(!saves.ready) add(Action::locked,"Reading logbook");
            else {
                if(p.campaign&&!canResume&&!(features::act_one&&p.actComplete)) {
                    hint="Your saved flight is unavailable in this build.";
                    add(Action::locked,"Checkpoint saved",std::string(sim::campaign::name(p.mission).row));
                    next(Page::confirm,"New Campaign");
                } else if(p.actComplete) {
                    hint="Act One complete. Replay a flight to collect missing medals.";
                    next(Page::missions,"Mission logbook","Act One complete");
                    next(Page::confirm,"New Campaign");
                } else if(p.campaign) {
                    const auto& now=sim::campaign::name(p.mission);
                    add(Action::continueGame,"Continue",std::string(now.row));
                    const auto where=p.beat?"Checkpoint "+std::to_string(p.beat):
                        p.briefPending?"Briefing":routeLabel(p.mission,sim::outbound::Phase(p.section),p.station);
                    hint=std::string(Options::plane(p.campaignJet))+"  /  "+(p.mode?"Sim":"Easy")+"  /  "+where;
                    next(Page::confirm,"New Campaign");
                } else add(Action::newGame,"New Campaign");
                aircraft(); mode();
                adjust(Action::difficulty,"Difficulty",Options::challenges[std::size_t(o.difficulty)]);
                if(features::act_one) {
                    if(!p.actComplete)next(Page::missions,"Mission logbook");
                    next(Page::hangar,"Hangar");
                }
            }
            backRow();
            break;
        case Page::missions:
            header="MISSION LOGBOOK";
            hint=saves.warning().empty()?"Replay for medals. Your campaign checkpoint stays saved.":
                "Replay for medals. Keep your place in this session.";
            for(int n=1;n<=::game::available;++n) {
                const auto title=std::string(sim::campaign::name(n).row);
                switch(::game::chapters.entry(p,n)) {
                    using Entry=::game::LogEntry;
                    case Entry::locked:add(Action::locked,title,"Locked");break;
                    case Entry::start:add(Action::newGame,title,"Fly");break;
                    case Entry::resume:add(Action::continueGame,title,"Continue");break;
                    case Entry::replay:add(Action::startMission,title,"Replay",n);break;
                }
            }
            next(Page::hangar,"Hangar");
            backRow();
            break;
        case Page::hangar: {
            header="HANGAR";
            hint="Medals unlock decorations only. Your handling stays the same.";
            constexpr std::array slots{"Camouflage","Nose art","Call-sign badge"};
            for(std::size_t slot=0;slot<slots.size();++slot) {
                const int n=p.livery[slot];
                bool any=false;
                for(int i=1;i<=::game::available;++i)any|=p.owned(slot,i);
                if(any)adjust(Action::equip,slots[slot],n?std::string(sim::campaign::name(n).title):"Original",int(slot));
                else add(Action::locked,slots[slot],slot==0?"Finish a mission":slot==1?"Fly a clean run":"Find a duck");
            }
            backRow();
            break;
        }
        case Page::confirm:
            header="NEW CAMPAIGN";
            hint="Restart Wet Feet? Earned medals stay in your logbook.";
            add(Action::back,"Keep current flight");
            add(Action::newGame,"Restart campaign");
            break;
        case Page::free:
            header="FREE FLIGHT";
            hint="Choose where to start. There are no enemies in Free Flight.";
            if(saves.ready && p.freeFlight) add(Action::resumeFree,"Resume flight",
                std::string(Options::plane(p.freeJet))+(p.freeMode?"  /  Sim":"  /  Easy"));
            next(Page::chart,"Florida chart",std::string(::world::places()[std::size_t(destination)].name));
            add(Action::launch,"Air start");
            add(Action::runway,"Take off","Fort Loofah");
            add(Action::approach,"Landing practice","Fort Loofah");
            aircraft(); mode(); backRow();
            break;
        case Page::range:
            header="PRACTICE RANGE";
            hint="The squad waits for your first shot. T selects a target.";
            add(Action::range,"Begin practice","Fort Loofah");
            aircraft(); mode(); adjust(Action::difficulty,"Difficulty",Options::challenges[std::size_t(o.difficulty)]); backRow();
            break;
        case Page::chart:
            header="FLORIDA";
            hint="Choose a marker on the chart or use the arrow keys.";
            adjust(Action::selectPoint,"Destination",std::to_string(destination+1)+" / "+std::to_string(::world::places().size()));
            if(flying) add(Action::waypoint,"Set waypoint");
            if(!mission && !sparring) add(Action::flyTo,flying?"Fly from here":"Start here");
            backRow();
            break;
        case Page::pause:
            header="PAUSED";
            hint=mission?std::string(sim::campaign::name(number).label):sparring?"TRAINING    /    PRACTICE RANGE":"FREE FLIGHT";
            add(Action::close,"Resume flight");
            if(!mission&&!sparring) {
                next(Page::chart,"Florida chart","M");
                add(saves.ready && !saves.readOnly() ? Action::savePosition:Action::locked,"Save position");
            }
            if(features::photo) add(Action::photo,"Photo mode","P");
            add(Action::checkpoint,mission?"Retry checkpoint":"Restart flight");
            next(Page::options,"Options");
            next(Page::help,"Flight Manual");
            add(Action::backToTitle,"Return to title");
            break;
        case Page::options:
            header="OPTIONS";
            if(!flying) mode();
            next(Page::sound,"Sound"); next(Page::video,"Graphics"); next(Page::controls,"Controls");
            adjust(Action::metric,"Units",o.metric?"Metric":"Knots and feet");
            adjust(Action::hints,"Flight tips",toggle(o.hints));
            if(!flying) next(Page::credits,"Credits");
            backRow();
            hint="Changes are saved on this device.";
            break;
        case Page::sound:
            header="SOUND";
            for(std::size_t i=0;i<o.gains.size();++i) adjust(Action::slider,Options::names[i],percent(o.gains[i]),int(i));
            adjust(Action::captions,"Captions",toggle(o.captions)); backRow();
            hint="Left and right adjust levels. Master controls the opening film mix.";
            break;
        case Page::video:
            header="GRAPHICS";
            adjust(Action::quality,"Preset",Options::profiles[std::size_t(o.quality)]);
            if(o.quality!=4) {
                adjust(Action::msaa,"4x MSAA",toggle(o.msaa));
                adjust(Action::scale,"Upscaling",Options::scaling[std::size_t(o.upscale)]);
            } else {
                add(Action::locked,"4x MSAA","Required"); add(Action::locked,"Upscaling","Off");
            }
            adjust(Action::fov,"Field of view",integer(o.fov)+" deg");
            adjust(Action::steady,"Reduced effects",toggle(o.steady));
            for(std::size_t i=0;i<o.comfort.size();++i) adjust(Action::comfort,Options::sliders[i],percent(o.comfort[i]),int(i));
            if(photo.canChoose(o.samples(),o.upscale)) {
                adjust(Action::photoLight,"Path Traced",o.photos.trace?"On in Photo":"Off in Photo");
                hint="Path Traced works in Photo mode only. 4x MSAA turns off upscaling.";
            } else {
                add(Action::locked,"Path Traced",photo.prepared?"Settings conflict":"Unavailable");
                hint=photo.restriction(o.samples(),o.upscale);
            }
            backRow();
            break;
        case Page::controls:
            header="CONTROLS";
            adjust(Action::invert,"Invert pitch",toggle(o.invert));
            next(Page::bindings,"Edit bindings");
            add(Action::restore,"Restore bindings");
            next(Page::help,"Flight Manual"); backRow();
#ifdef _WIN32
            hint="F11 switches fullscreen. X slows down without using Ctrl.";
#else
            hint="X slows down without using Ctrl. On a Mac this also avoids Ctrl + Space.";
#endif
            break;
        case Page::bindings:
            header="BINDINGS";
            adjust(Action::source,"Device",bindings.source==BindingMenu::Source::keyboard?"Keyboard":bindings.source==BindingMenu::Source::pad?"Gamepad":"Flight stick");
            for(std::size_t i=0;i<controlSlots.size();++i) {
                if(bindings.source!=BindingMenu::Source::keyboard && controlSlots[i].slot>0) continue;
                add(Action::rebind,controlSlots[i].label(o.invert),bindings.value(int(i),pilot),int(i));
            }
            backRow();
            hint=bindings.note.empty()?"Select a control to change it. Press Esc to go back.":bindings.note;
            break;
        case Page::help:
            header="FLIGHT MANUAL";
            next(Page::bindings,"View or edit bindings");backRow();
            break;
        case Page::credits: header="CREDITS";backRow();break;
        case Page::debrief: {
            if(sparring) {
                header="RANGE EXIT";
                hint="The practice area ends here. Choose Free Flight to explore Florida.";
                add(Action::range,"Restart practice");
                add(Action::backToTitle,"Return to title");
                break;
            }
            header=victory?(replayMission?"REPLAY COMPLETE":number==sim::campaign::last?"ACT ONE COMPLETE":
                    number==1?"CLEAR TO TAXI":"MISSION COMPLETE"):"TRY AGAIN";
            hint=outcome;
            const bool goHome=victory&&(replayMission?!canResume:number==::game::available);
            if(!victory)add(Action::checkpoint,"Retry checkpoint");
            else if(goHome)add(Action::backToTitle,"Return to title");
            else if(replayMission)
                add(Action::continueGame,"Resume campaign",std::string(sim::campaign::name(p.mission).title));
            else add(Action::advanceMission,"Next mission",std::string(sim::campaign::name(number+1).title));
            if(victory&&hasPass)add(Action::watchPass,"Watch best pass");
            add(Action::finish,(victory?"Replay ":"Restart ")+std::string(sim::campaign::name(number).title));
            if(!goHome)add(Action::backToTitle,"Return to title");
            break;
        }
    }
    selected=std::clamp(selected,0,std::max(0,int(rows.size())-1));
    // A feature gate or save-state change can disable the current row.
    if(!rows.empty()&&!rows[std::size_t(selected)].enabled()) {
        const auto nextRow=std::ranges::find_if(rows,&Row::enabled);
        if(nextRow!=rows.end())selected=int(nextRow-rows.begin());
    }
}

void Menu::change(const Row& r,int by,Command& request,engine::input::Actions& pilot) {
    auto& o=options;
    const auto slider=[&](float& value){value=std::clamp(value+float(by)*choices::volume_step,0.f,1.f);};
    switch(r.action) {
        case Action::submenu: push(Page(r.arg));return;
        case Action::back: request.action=back();return;
        case Action::locked: return;
        case Action::mode: o.mode=o.mode==sim::Mode::easy?sim::Mode::sim:sim::Mode::easy; break;
        case Action::aircraft: o.aircraft=sim::Jet(cycle(int(o.aircraft),by,int(Options::planes.size())));break;
        case Action::difficulty: o.difficulty=cycle(o.difficulty,by,3);break;
        case Action::metric: o.metric=!o.metric;break;
        case Action::captions: o.captions=!o.captions;break;
        case Action::hints: o.hints=!o.hints;break;
        case Action::invert: o.invert=!o.invert;break;
        case Action::steady: o.steady=!o.steady;break;
        case Action::fov: o.fov=std::clamp(o.fov+choices::zoom_step*float(by),clipping::fov_min_deg,clipping::fov_max_deg);break;
        case Action::slider: slider(o.gains[std::size_t(r.arg)]);break;
        case Action::comfort: slider(o.comfort[std::size_t(r.arg)]);break;
        case Action::photoLight:
            if(!photo.toggle(o.photos,true,false,o.samples(),o.upscale))return;
            break;
        case Action::quality:
            o.quality=cycle(o.quality,by,int(Options::profiles.size()));
            if(o.quality==4) o.upscale=0;
            request.graphics=true;break;
        case Action::msaa:
            o.msaa=!o.msaa;
            if(o.msaa)o.upscale=0;
            request.graphics=true;break;
        case Action::scale:
            o.upscale=cycle(o.upscale,by,int(Options::scaling.size()));
            if(o.upscale)o.msaa=false;
            request.graphics=true;break;
        case Action::rebind: bindings.begin(r.arg,pilot,o.invert);return;
        case Action::source:
            bindings.source=bindings.source==BindingMenu::Source::keyboard?BindingMenu::Source::pad:
                bindings.source==BindingMenu::Source::pad?BindingMenu::Source::joystick:BindingMenu::Source::keyboard;
            bindings.note.clear();return;
        case Action::restore:
            pilot.reset();host::settings().set("controls",pilot.save());message("Original controls restored.");return;
        case Action::selectPoint:
            destination=cycle(destination,by,int(::world::places().size()));return;
        default: request.action=r.action;request.argument=r.arg;request.direction=by;return;
    }
    o.write();
    request.changed=true;
}

void Menu::sampleAxes() {
    bindings.sample();
    if(!active()) {finger.reset(); tapAt.reset(); return;}
    // Contacts disappear on release. Keep the last single contact until the
    // engine reports a tap, even when no fixed step ran on the press frame.
    // A tap with no recorded position must never use a stale mouse location.
    const auto contacts=host::devices->contacts();
    for(const auto& event:host::devices->events()) {
        if(event.control.kind==engine::input::Kind::touch &&
           event.control.code==unsigned(engine::input::Touch::tap) && event.value.x>0)
            tapAt=finger;
    }
    if(contacts.size()==1)finger=contacts.front().at;
    else finger.reset();
}

Command Menu::step(const Keys& key,engine::input::Actions& pilot,const ::game::Saves& saves,const Layout& view) {
    Command result;
    if(!active())return result;
    noteTime=std::max(0.f,noteTime-sim::tick);
    if(noteTime==0)note.clear();
    if(key.pressed(Key::back) || (chart()&&key.pressed(Key::chart))) {
        result.action=back(); result.select=true;return result;
    }
    if(page==Page::title && key.pressed(Key::quick)) {result.action=Action::launch;return result;}
    if(rows.empty())populate(saves,pilot);
    if(rows.empty())return result;
    const bool tap=key.pressed(Key::tap);
    const auto pointer=tap?std::exchange(tapAt,std::nullopt):host::devices->pointer();
    const bool click=tap || key.pressed(Key::pick);
    int changeBy=0;
    if(pointer && (*pointer!=lastPointer||click)) {
        if(!tap)lastPointer=*pointer;
        const V2 p=*pointer/view.scale;
        if(chart() && p.x>=mapX && p.x<mapX+mapSize && p.y>=mapY && p.y<mapY+mapSize && click) {
            const V2 uv=(p-V2(mapX,mapY))/mapSize;
            int n=0;
            float distance=1e6f;
            for(const auto& dest : ::world::places()) {
                const auto d=glm::distance(::world::mapUV(dest.position),uv);
                if(d<distance) {distance=d;destination=n;}
                ++n;
            }
            selected=1;result.select=true;
            return result;
        }
        const int i=page==Page::title?Deck(view,features::range).hit(p):hit(p);
        if(i>=0 && rows[std::size_t(i)].enabled()) {
            result.select=selected!=i; selected=i;
            if(click) changeBy=rows[std::size_t(i)].adjustable && p.x<x+width*.69f?-1:1;
        } else if(click) return result;
    }
    const int vertical=int(key.repeated(Key::down)||key.pressed(Key::scrollDown))-int(key.repeated(Key::up)||key.pressed(Key::scrollUp));
    if(vertical) {
        for(std::size_t i=0; i<rows.size(); ++i) {
            selected=cycle(selected,vertical,int(rows.size()));
            if(rows[std::size_t(selected)].enabled())break;
        }
        result.select=true;
    }
    const auto row=rows[std::size_t(selected)];
    // A graphics change may take longer than a key's repeat delay. Hold
    // to scrub a range, but only advance a discrete choice once per press.
    const bool scroll=row.action==Action::slider || row.action==Action::comfort ||
                      row.action==Action::fov || row.action==Action::selectPoint;
    const auto turn=[&](Key k){return scroll?key.repeated(k):key.pressed(k);};
    const int horizontal=int(turn(Key::right))-int(turn(Key::left));
    if(page==Page::title && horizontal && !vertical && !click) {
        const int next=Deck(view,features::range).sideways(selected,horizontal);
        result.select=next!=selected;
        selected=next;
        return result;
    }
    if(horizontal && row.adjustable)changeBy=horizontal;
    else if(key.pressed(Key::accept)||key.pressed(Key::quick))changeBy=1;
    if(changeBy && row.enabled()) {
        result.select=row.adjustable;result.confirm=!row.adjustable;
        change(row,changeBy,result,pilot);
    }
    return result;
}
} // namespace ui
