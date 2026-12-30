#pragma once
#include "game/bookmark.hpp"
#include "game/save_status.hpp"
#include "features.hpp"
#include "host/game.hpp"
#include "world/geo.hpp"

namespace game {
inline constexpr int available=features::campaign?(features::act_one?sim::campaign::last:1):0;
inline constexpr CampaignAccess chapters{
    available,{false,features::swan_route,features::tide_route,features::needle_route,features::peel_route}
};

inline void fields(engine::save::Fields& f, Logbook& v) {
    f("campaign",v.campaign); f("freeFlight",v.freeFlight);
    f("mission",v.mission); f("beat",v.beat); f("difficulty",v.difficulty); f("mode",v.mode);
    f("actStarted",v.actStarted); f("briefPending",v.briefPending); f("actComplete",v.actComplete);
    f("points",v.points); f("pops",v.pops); f("hits",v.hits); f("found",v.found);
    f("mouthfuls",v.mouthfuls);
    f("route",v.section); f("station",v.station);
    f(v.mission==sim::campaign::barges?"cargo":"tankMissiles",v.stores);
    f("camouflage",v.livery[0]); f("noseArt",v.livery[1]); f("callsign",v.livery[2]);
    f("campaignJet",v.campaignJet,{"tangent","pulp_wagon","zephyr_peel"});
    f("freeJet",v.freeJet,{"tangent","pulp_wagon","zephyr_peel"});
    f("medals",v.medals); f("freeMode",v.freeMode); f("position",v.position);
    f("heading",v.heading); f("speed",v.speed); f("grounded",v.grounded); f("destination",v.destination);
}

class Saves : public SaveStatus {
    bool dirty = false;
    double elapsed{};
    engine::save::Store store{host::saveOptions()};

    void flush() {
        if (!ready || !dirty || readOnly() || !pilot.valid(int(::world::places().size()))) return;
        engine::save::Parts parts;
        parts.put("pilot",pilot);
        dirty=false;
        const auto place=pilot.campaign?std::string(sim::campaign::name(pilot.mission).title):"Free Flight";
        store.save("pilot", parts, {.title="Commando",.place=place,.played=elapsed},
            [this](const auto& result) {
                wrote(bool(result));
                note=result ? "Progress saved" : result.message;
                notice=play_data::notice_s;
            });
    }
  public:
    Logbook pilot;
    bool ready=false;
    std::string note;
    float notice{};
    Saves() {
        store.list([this](const auto& status,std::span<const engine::save::Entry> list) {
            if (!status) {
                note="Storage unavailable. Progress lasts until exit."; unavailable(); ready=true; notice=play_data::notice_s;
                return;
            }
            for(const auto& item : list) if(item.slot=="pilot") {
                store.load(item.slot,[this](engine::save::Loaded& data) {
                    Logbook restored;
                    if(data && data.parts.get("pilot",restored) && restored.valid(int(::world::places().size()))) {
                        if(features::act_one)restored.upgrade();
                        pilot=std::move(restored); elapsed=data.entry.played;
                    } else {
                        note="Save unreadable. Original kept."; protect(); notice=play_data::notice_s;
                    }
                    ready=true;
                });
                return;
            }
            ready=true;
        });
    }
    void request() { if(!host::quiet&&!readOnly()) dirty=true; }
    void leave() { flush(); store.finish(); }
    void advance(float seconds,bool playing) {
        store.update();
        if (playing) elapsed+=seconds;
        notice=std::max(0.f,notice-seconds);
        if(!store.busy()) flush();
    }
};
} // namespace game
