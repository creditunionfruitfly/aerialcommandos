#include "sound/mix.hpp"
#include "title_mix.hpp"
#include "gag_data.hpp"
#include "gesture.hpp"
#include <cmath>

namespace audio {
namespace m=mix_levels;
namespace g=s::groups;

Deck::Deck(const std::filesystem::path& root):sounds(root/"sounds",{.volume=host::quiet?0.f:1.f}) {
    engines=sounds.group("engines");
    vitamins=sounds.group("vitamins");
    weapons=sounds.group("weapons");
    (void)sounds.duck(g::music,g::speech);
    const s::Duck rule{.volume=m::radio_dip,.attack=m::dip_attack_s,.from=m::dip_hz};
    (void)sounds.duck(engines,g::speech,rule);
    (void)sounds.duck(engines,vitamins,rule);
    (void)sounds.hold(weapons,m::weapons_peak);
    (void)sounds.save("Canopy",{{engines,m::cockpit_gain,m::cockpit_hz}});
    (void)sounds.save("Map",{{g::effects,m::paused_gain,m::paused_hz},{g::music,m::menu_music}});
    (void)sounds.save("Under",{{g::effects,m::below_gain,m::below_hz}});
}

void Deck::gains(const ui::Options& options) {
    const auto& sliders=options.gains;
    sounds.volume(g::all,host::quiet?0.f:sliders[0]);
    sounds.volume(g::music,sliders[1]); sounds.volume(g::effects,sliders[2]);
    sounds.volume(g::speech,sliders[3]); sounds.volume(g::menus,sliders[4]);
}

s::Voice Deck::loop(std::string_view name,s::Group group) {
    return sounds.play("loops/loop_"+std::string(name),{.volume=0,.loop=true,.group=group});
}
void Deck::effect(std::string_view name,s::Group group) {
    (void)sounds.play("fx/fx_"+std::string(name)+"_01",{.group=group});
}

void Deck::menu(bool confirm) {
    (void)sounds.play(confirm?"fx/fx_menu_accept_01":"fx/fx_menu_select_01",
                      {.volume=confirm?m::accept:m::click,.group=g::menus});
}
void Deck::silence() {
    if(paused)sounds.resume(g::speech);
    sounds.stop(g::effects,m::fade_s); sounds.stop(g::speech,m::fade_s);
    sounds.stopMusic({.when=s::When::now,.fade=title_mix::fade_s});
    if(title)(void)sounds.stop(title,title_mix::fade_s);
    for(const auto* part:{"Map","Canopy","Under"})(void)sounds.blend(part,0,m::fade_s);
    musicCue=-1; title={}; swallow={}; airborne=inSeat=paused=underwater=important=false;
    gunTail=lastPower=captionLeft=0; spoken.clear();
}
void Deck::playTitle() {
    if(host::quiet)return;
    silence();
    title=sounds.play("title",{.volume=title_mix::gain,.loop=title_mix::loop,.group=g::music});
    // Give the theme first place in the queue. Decode short cues before the
    // first spoken line and the burst of engine voices at the runway.
    if(!primed) {
        primed=true;
        // On slower decoders the bottle can otherwise wait behind all the
        // combat and aircraft sounds, past the mixer's late-play deadline.
        const auto menuCue=[](std::string_view name){return name.starts_with("fx/fx_menu_");};
        const auto boarding=[](std::string_view name){
            return name=="fx/fx_vitamins_rattle_full_01"||name=="fx/fx_vitamins_pour_01"||
                   name=="fx/fx_vitamins_gulp_01"||name=="fx/fx_pencil_01";
        };
        for(const auto name:radio::flight_cues)if(menuCue(name))(void)sounds.load(name);
        for(const auto& line:radio::lines)if(line.id.starts_with("m01.brief."))(void)sounds.load(line.file);
        for(const auto name:radio::flight_cues)if(boarding(name))(void)sounds.load(name);
        for(const auto& line:radio::lines)
            if(!line.id.starts_with("film.")&&!line.id.starts_with("m01.brief."))(void)sounds.load(line.file);
        for(const auto name:radio::flight_cues)if(!menuCue(name)&&!boarding(name))(void)sounds.load(name);
    }
}
void Deck::music(int index) {
    if(musicCue==index)return;
    static constexpr std::array cues{"music/mus_loofah_calm","music/mus_loofah_fight","music/mus_loofah_finale"};
    const s::Music score{.layers={{cues[std::size_t(index)],m::music_volume}},.tempo=m::tempo};
    sounds.music(score,{.when=musicCue<0?s::When::now:s::When::bar,.fade=m::music_fade_s,.along=musicCue>=0});
    musicCue=index;
}
void Deck::launch(const sim::Encounter& f) {
    if(host::quiet)return;
    silence(); airborne=true;
    idle=loop("tangent_idle",engines); flight=loop("tangent_flight",engines); burner=loop("tangent_burner",engines);
    wind=loop("air_rush",g::effects); inside=loop("tangent_cockpit",g::effects); shore=loop("shore",g::effects);
    buffet=loop("buffet",engines);
    if(f.campaign||f.sparring) {
        gun=loop("carrotgun",weapons); warning=loop("missile",weapons);
        lock=loop("locked",weapons); seek=loop("seek",weapons);
        music(0);
    }
}
void Deck::say(std::string_view cue,bool order) {
    if(important&&captionLeft>0&&!order)return;
    for(const auto& line:radio::lines)if(line.id==cue) {
        if(voice)(void)sounds.stop(voice,m::attack_s);
        if(!host::quiet)voice=sounds.play(line.file,{.group=g::speech});
        captionLeft=line.length+m::voice_margin_s;
        spoken=line.caption; important=order;
        return;
    }
}
void Deck::briefingGulp() {
    swallow=sounds.play("fx/fx_vitamins_gulp_01",{.volume=m::brief_gulp_gain,.fade=m::brief_foley_fade_s,
                        .from=m::brief_gulp_from_s,.group=vitamins});
}
void Deck::pencil() {
    // The long second sound in the flight take would cover the new call sign.
    if(swallow)(void)sounds.stop(swallow,m::attack_s);
    (void)sounds.play("fx/fx_pencil_01",{.volume=m::brief_pencil_gain,.fade=m::brief_foley_fade_s,
                      .from=m::brief_pencil_from_s,.group=g::effects});
}
void Deck::splash(glm::vec3 point) {
    if(!host::quiet)(void)sounds.play("fx/fx_orange_splash_01",{.group=weapons,.at=point,
        .space={.close=m::far_hit_m,.reach=m::far_reach_m}});
}
void Deck::step(const sim::State& jet,const sim::State& previous,const sim::Input& command,const sim::Encounter& f) {
    time(sim::tick);
    gunTail=std::max(0.f,gunTail-sim::tick);
    if(!host::quiet) {
        if(command.gear||jet.body.gearTarget!=previous.body.gearTarget)effect("gear_down");
        if(command.flaps||jet.body.flapTarget!=previous.body.flapTarget)effect("flaps");
        if(jet.grounded&&!previous.grounded)effect("touchdown");
        if(lastPower<m::burner_at&&jet.throttle>=m::burner_at)effect("tangent_burner",engines);
        lastPower=jet.throttle;
    }
    if(!host::quiet&&f.bottle.visible) {
        const auto& b=f.bottle;
        if(b.idle) {
            const auto shake=gag_data::idle_seconds*gesture::closed;
            if(b.seconds>=shake&&b.seconds-sim::tick<shake)vitamin("vitamins_rattle_empty");
        } else {
            const auto pour=gag_data::dogfight_seconds*gesture::fly_from;
            const auto swell=gag_data::dogfight_seconds*gesture::lower;
            if(b.seconds>=pour&&b.seconds-sim::tick<pour)vitamin("vitamins_pour");
            if(b.seconds>=swell&&b.seconds-sim::tick<swell)vitamin("vitamins_cheeks");
        }
    }
    for(int i=0;i<f.eventCount;++i) {
        const auto& event=f.events[std::size_t(i)];
        using C=sim::Cue;
        if(event.cue==C::shot){gunTail=m::gun_tail_s;continue;}
        if((event.cue==C::rattle||event.cue==C::idle)&&captionLeft==0) {
            spoken=gag_data::rattle_caption;
            important=false;
            captionLeft=event.cue==C::idle?gag_data::idle_seconds*gesture::inspect:gag_data::rattle_lead_before_picture_s;
        }
        if(event.cue==C::vitamins) {
            say(event.subject==1?"call.vitamins.01":"call.vitamins.02");
        } else if(event.cue==C::line) {
            static constexpr std::array beats{"m01.departure","m01.range","m01.parade","m01.approach"};
            say(beats[std::size_t(f.beat)],true);
        } else if(event.cue==C::victory)say("m01.finish",true);
        else if(event.cue==C::juiced)say("call.juiced",true);
        else if(event.cue==C::lock&&captionLeft==0)say("call.lock");
        else if(event.cue==C::puncture&&f.hits==1&&captionLeft==0)say("m01.first_hit.01");
        if(host::quiet)continue;
        const auto at=[&](std::string file) {
            (void)sounds.play("fx/fx_"+file,{.group=weapons,.at=event.position,
                .space={.close=m::far_hit_m,.reach=m::far_reach_m}});
        };
        switch(event.cue) {
            case C::firedMissile:effect("missile_launch",weapons);break;
            case C::droppedOrange:effect("orange_drop",weapons);break;
            case C::peel:effect("flares",weapons);break;
            case C::steam:effect("carrotgun_steam",weapons);break;
            case C::puncture:at("carrot_hit_0"+std::to_string(1+variant++%3));break;
            case C::pop:at("pop_big_01");break;
            case C::crew:at("umbrella_01");break;

            case C::leak:at("rip_01");break;
            case C::hit:effect("orange_burst",weapons);break;
            case C::idle:vitamin("vitamins_rattle_empty");break;
            case C::rattle:vitamin(event.subject==1?"vitamins_rattle_full":"vitamins_rattle_half");break;
            case C::gulp:vitamin("vitamins_gulp");break;
            case C::stowed:sounds.stop(vitamins,m::fade_s);break;
            default:break;
        }
    }
}
void Deck::render(const sim::State& jet,const sim::Encounter& f,bool cockpit,bool stopped) {
    if(!airborne||host::quiet)return;
    if(stopped!=paused) {
        paused=stopped;
        (void)sounds.blend("Map",paused?1.f:0.f,m::fade_s);
        if(paused)sounds.pause(g::speech); else sounds.resume(g::speech);
    }
    if(paused)return;
    if(cockpit!=inSeat) {
        inSeat=cockpit;
        (void)sounds.blend("Canopy",inSeat?1.f:0.f,m::fade_s);
    }
    if(jet.bailed!=underwater) {
        underwater=jet.bailed;
        (void)sounds.blend("Under",underwater?1.f:0.f,m::fade_s);
    }
    const auto clamp=[](float n){return std::clamp(n,0.f,1.f);};
    const float power=jet.bailed?0.f:clamp(jet.throttle);
    const float speed=clamp(jet.speed/m::wind_speed);
    const auto volume=[&](s::Voice v,float level){(void)sounds.volume(v,level,m::attack_s);};
    volume(idle,m::idle*(1-power));
    volume(flight,m::engine*std::sqrt(power));
    volume(burner,m::burner*clamp((power-m::burner_at)/(1-m::burner_at)));
    volume(inside,cockpit?m::inside:0);
    volume(wind,m::wind*speed);
    volume(shore,m::shore*clamp(1-jet.position.y/m::shore_range_m));
    volume(buffet,m::buffet*(jet.stall?1:clamp(std::abs(jet.load-1)/m::buffet_g)));
    (void)sounds.pitch(idle,std::lerp(m::idle_pitch_min,m::idle_pitch_max,power));
    (void)sounds.pitch(flight,std::lerp(m::engine_pitch_min,m::engine_pitch_max,speed));
    if(!f.campaign&&!f.sparring)return;
    volume(gun,gunTail>0?m::gun:0);
    volume(warning,f.hud.incoming?m::warning:0);
    volume(lock,f.stock.lock>=1&&f.stock.missiles>0?m::lock:0);
    volume(seek,f.stock.lock>0&&f.stock.lock<1&&f.stock.missiles>0?m::seek:0);
    const bool action=f.beat==sim::Beat::range||f.beat==sim::Beat::parade||f.provoked>0;
    music(f.beat==sim::Beat::approach?2:action?1:0);
}
} // namespace audio
