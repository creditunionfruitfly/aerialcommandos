#include "world/geo.hpp"
#include "airfield.hpp"
#include "chart_palette.hpp"
#include "chart_settings.hpp"
#include "coasts.hpp"
#include "cladding.hpp"
#include "runway.hpp"
#include "skyway.hpp"
#include "world/boardwalk.hpp"
#include "world/box_section.hpp"
#include "world/bayside.hpp"
#include "world/skyline.hpp"
#include "world/shoretrees.hpp"
#include "world/eola.hpp"
#include "world/park.hpp"
#include "world/grove.hpp"

#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
void fishingPiers(glm::vec3 center) {
    const auto up = glm::vec3(0,1,0);
    const auto& paths = world::tampa::boardwalks();
    check(paths.size() == 2, "Expected a fishing pier on each approach");
    for (const auto& path : paths) {
        check(path.size() > 1, "Missing landing stations");
        const bool north = path.front().frame.s < 0;
        const auto& tip = north ? path.back() : path.front();
        const auto& foot = north ? path.front() : path.back();
        check(tip.width > fishing::width_m && foot.width == fishing::width_m, "Fishing pier overlooks");
        const auto landing = center + foot.frame.at;
        check(std::abs(world::height(landing.x,landing.z) - landing.y) < .03f, "Fishing pier misses shore");
        check(std::abs(tip.frame.at.y - fishing::level_m) < .01f, "Pier tip elevation");
        for (std::size_t i = 0; i < path.size(); ++i) {
            const auto& point = path[i];
            const auto& frame = point.frame;
            const auto p = frame.at + center;
            check(world::protectedFlight(p.x,p.z), "Fishing pier outside the quiet region");
            const auto lane = world::tampa::section(frame.s);
            const auto clear = glm::dot(lane.at-frame.at,lane.right);
            check(clear > (point.width + bridge_layout::width_m)*.5f, "Fishing pier intrudes on road");
            for (const float side : {-1.f,1.f}) {
                const auto q = center + frame.site(point.pile(side), fishing::tide_m*.5f);
                check(world::obstacle(q - frame.along, q + frame.along), "Fishing pier pile missed");
            }
            if (i == 0) continue;
            const auto mid = center + (path[i-1].frame.at+frame.at)*.5f;
            const auto hit = world::raycast(mid + up*fishing::level_m, -up, fishing::level_m);
            check(hit && std::abs(hit->position.y - mid.y - fishing::rail_m) < .05f, "Fishing pier deck sweep");
            const auto over = mid + up*(fishing::rail_m + 1);
            check(!world::obstacle(over - frame.along, over + frame.along), "Fishing pier approach obstructed");
        }
    }
}
void causeways(glm::vec3 center) {
    namespace a = world::tampa::approach;
    for (const auto key : a::keys) {
        for (const auto knot : key) {
            const auto s = glm::clamp(knot.x, key.front().x + causeway::open_m, key.back().x - causeway::open_m);
            const auto width = a::limits(key,s);
            check(width.y - width.x > 4*causeway::open_m, "Too little room for beach shoulder");
            const auto point = [&](float x) {
                return a::position(s,x) + glm::vec2(center.x,center.z);
            };
            const auto inland = point((width.x + width.y)*.5f);
            check(world::protectedFlight(inland.x, inland.y), "Unprotected causeway");
            check(std::abs(world::height(inland.x, inland.y) - causeway::crown_m) < .03f, "Missing causeway");
            for (const float side : {-1.f,1.f}) {
                const float edge = side < 0 ? width.x : width.y;
                const auto outer = point(edge + side*causeway::shelf_m);
                const auto inner = point(edge - side*causeway::foreshore_m);
                check(world::height(outer.x,outer.y) == 0, "Causeway extends past the measured shore");
                check(world::height(inner.x,inner.y) >= causeway::base_m-.03f, "Missing dry edge");
            }
        }
    }
    const auto grove = world::tampa::groveCenter();
    const auto& planting = world::tampa::shadeTrees();
    check(!planting.trees.empty() && !planting.palms.empty(), "Empty shade planting");
    const auto survey = [&](glm::vec3 base, glm::vec3 crown) {
        check(glm::length(base)<bay_grove::reserve_m, "Tree outside sweep radius");
        const auto q = a::localPoint({grove.x+base.x,grove.z+base.z});
        check(std::abs(q.y-world::tampa::lateral(q.x))>bay_grove::safe_m-.05f, "Planting on road");
        check(world::height(grove.x+base.x,grove.z+base.z)>=causeway::crown_m-.03f, "Tree at waterline");
        const auto p = grove+crown;
        const auto half = glm::vec3(1,0,0);
        check(world::obstacle(p-half,p+half), "Tree crown missing from sweep");
    };
    for (const auto& tree : planting.trees)
        survey(tree.base,tree.base+glm::vec3(0,tree.height*canopy::shoulder,0));
    for (const auto& palm : planting.palms) survey(palm.base,palm.crown());
    for (const auto s : {causeway::north_cut_m, causeway::south_cut_m}) {
        const auto q = world::tampa::section(s);
        const auto across = q.right*bridge_layout::width_m;
        const auto p = center + q.site(0,1);
        check(!world::blocked(p-across,p+across), "Tidal cut is obstructed at midspan");
        check(world::height(p.x,p.z) == 0, "Tidal cut is dry");
    }
}
void waterfront(glm::vec3 city) {
    namespace h = world::tampa::river;
    namespace r = riverfront;
    const auto point = [&](glm::vec2 p) { return city+h::horizontal(p); };
    // Southern channels flow through the seam. Even over a flat bay floor,
    // the overlapping meshes used to introduce a visible step in clear water.
    const float bed=-river_grid::bed_m*.5f;
    const float slope=1.5f*(river_grid::bed_m+river_grid::depress_m)/
                      (ground_detail::district_edge_m-river_grid::edge_m);
    unsigned cuts=0;
    for (unsigned x=0;x<h::side;++x) {
        float last=bed;
        for (unsigned j=0;j<h::side && j*river_grid::step_m<ground_detail::district_edge_m;++j) {
            const auto z=h::side-1-j;
            if (!h::cell(x,z).wet()) break;
            const auto p=h::xz(point(h::position(x,z)));
            const auto depth=std::max(h::level(x,z),h::grade(p,bed,true));
            check(depth<0 && std::abs(depth-last)<=slope*river_grid::step_m,
                  "Bay relief changed step at the district seam");
            if (last>depth) ++cuts;
            last=depth;
        }
    }
    check(cuts>0,"No open channel in southern district overlap");
    unsigned wet=0;
    for (unsigned z=0; z<h::side; ++z) {
        for (unsigned x=0; x<h::side; ++x) {
            const auto q=h::cell(x,z);
            wet+=q.wet();
            const auto local=h::position(x,z);
            if (h::margin(local)<river_grid::edge_m) continue;
            const auto p=point(local);
            const auto low=h::grade(h::xz(p),q.height(),true);
            check(q.wet() ? low<0 : low>0,"Regional bank changes shoreline at distance");
            check(std::abs(world::height(p.x,p.z)-std::max(0.f,q.height()))<.03f,
                  "Surveyed river bank disagrees with flight terrain");
        }
    }
    check(wet==unsigned(river_grid::wet_samples), "River coverage changed");
    check(std::abs(h::surface({})-4.9f)<.01f, "Unexpected surveyed grade at Tampa pin");
    check(std::size(world::urban::crossings)==9, "Missing low crossing");
    for (const auto& road : world::urban::crossings) {
        const h::Span span(road);
        check(span.low>0 && span.high>0, "Bridge does not meet land");
        check(span.length>2*road.ramp, "No level section");
        const auto mid=span.frame(span.length*.5f);
        for (int i=0; i<road.decks; ++i) {
            const auto p=city+mid.at(span.lane(i),0);
            check(world::obstacle(p-h::up*r::deck_m,p+h::up*r::barrier_m), "Missing road deck");
        }
        bool open=false;
        for (unsigned i=0;i<span.bays;++i) {
            const auto q=span.frame(span.length*(float(i)+.5f)/float(span.bays));
            const auto p=point(h::xz(q.center))+h::up;
            if (world::height(p.x,p.z)!=0) continue;
            if (!world::obstacle(p-q.across,p+q.across)) open=true;
        }
        check(open, "No clear water below span");
        if (road.house) {
            const auto roof=city+span.house().at(0,r::hut_m.y);
            check(world::obstacle(roof-h::up,roof+h::up), "Missing mechanism house");
        }
    }
    unsigned covered=0;
    for (const auto& bank : h::walks()) {
        const auto a=bank.start.at(bank.center(),0), b=bank.end.at(bank.center(),0);
        const auto middle=city+(a+b)*.5f;
        check(world::obstacle(middle-h::up,middle+h::up), "Walking route detached");
        if (!bank.covered) continue;
        ++covered;
        check(world::obstacle(middle+h::up*r::height_m,middle+h::up*(r::height_m+r::arch_m)),
              "Missing promenade shade");
        for (const auto& deck : world::urban::crossings) {
            const auto path=deck.approach();
            for (int i=0; i<=16; ++i) {
                const auto p=glm::mix(a,b,float(i)/16);
                check(path.gap(h::xz(p))>r::shelter_m*.5f,"Promenade shade meets a roadway");
            }
        }
    }
    check(covered==std::size(h::shelters),"Missing shade sections");
    const auto& plants=h::gardens();
    check(!plants.trees.empty() && !plants.palms.empty(), "Empty riverfront planting");
    const auto planted=[&](glm::vec3 root,glm::vec3 crown) {
        const auto p=city+root;
        check(world::height(p.x,p.z)>0,"Tree root in river");
        for (const auto& road : world::urban::arteries)
            check(road.gap(h::xz(root))>0, "Tree in street");
        const auto limb=city+crown;
        check(world::obstacle(limb-h::up,limb+h::up), "Canopy absent from sweep");
    };
    for (const auto& tree : plants.trees)
        planted(tree.base,tree.base+h::up*(tree.height*canopy::shoulder));
    for (const auto& palm : plants.palms) planted(palm.base,palm.crown());
}
void planted(std::span<const glm::vec3> survey,const world::woodland::Forest& plants) {
    for (const auto& site : survey) {
        check(std::any_of(plants.trees.begin(),plants.trees.end(),[&](const auto& tree) {
            return world::detail::xz(tree.base)==glm::vec2(site) && std::abs(site.z-tree.height)<.001f;
        }),"Dropped a measured canopy at the district edge");
    }
}
void skyline(glm::vec3 city, std::span<const world::urban::Building> lots, float reserve, float reference) {
    for (std::size_t i=0; i<lots.size(); ++i) {
        for (std::size_t j=0; j<i; ++j)
            check(!lots[i].touches(lots[j]), "Building lots overlap");
    }
    float top = 0;
    for (const auto& building : lots) {
        const auto roof = city + building.at({}, building.roof());
        const auto hit = world::raycast(roof + glm::vec3(0,1,0), {0,-1,0}, 2);
        check(hit && hit->normal.y > .99f && std::abs(hit->distance - 1) < .003f, "Roof ray missed");
        const auto a = city + building.at({-building.lot.size.x,0},building.roof() - 1);
        const auto b = city + building.at({building.lot.size.x,0},building.roof() - 1);
        check(world::obstacle(a,b), "Swept crossing missed building");
        check(!world::obstacle(roof + glm::vec3(0,1,0), roof + glm::vec3(0,5,0)), "Air over roof obstructed");
        check(glm::length(building.lot.center) + glm::length(building.lot.size) < reserve,
              "Building outside collision reserve");
        top = std::max(top, building.lot.height);
    }
    check(std::abs(top - reference*district::foot_m)<.001f, "Skyline reference height");
}
} // namespace

int main() {
    const auto all = world::places();
    check(all.size() == world::points().size() + 1 && all.front().id == "fort-loofah", "Incomplete route list");
    const auto checkSunSite = [](const world::Anchor& pin, world::Projected at) {
        const auto site = world::geographic(at);
        check(std::abs(site.latitude-pin.latitude)<coasts::max_error_deg &&
              std::abs(site.longitude-pin.longitude)<coasts::max_error_deg,
              "Sky location disagrees with the surveyed pin");
    };
    for (const auto& theater : world::theaters()) checkSunSite(theater,theater.point);
    for (const auto& point : world::points()) {
        bool found = false;
        for (const auto& theater : world::theaters()) {
            if (theater.id == point.theater) found = true;
            const auto local = world::local(point.point, theater.point, 17);
            const auto restored = world::projected(local, theater.point);
            checkSunSite(point,restored);
            check(local.y == 17 && (local.x > 0) == (point.point.east > theater.point.east) &&
                  (local.z > 0) == (point.point.north < theater.point.north), "Reversed theater coordinates");
            check(std::abs(restored.east - point.point.east) < 1e-8 &&
                  std::abs(restored.north - point.point.north) < 1e-8, "Projection drift");
        }
        check(found, "Missing theater");
    }
    for (const auto& item : all) {
        const auto p = item.position;
        const auto uv = world::mapUV(p);
        check(uv.x > 0 && uv.y > 0 && uv.x < 1 && uv.y < 1, "Place outside chart");
        const auto d = world::fromMap(uv) - p;
        check(std::hypot(d.x, d.z) < .125f, "Chart click misses place");
    }
    const auto bridge = world::tampa::bridge();
    check(world::protectedFlight(bridge.x, bridge.z), "Missing protection over the bridge");
    for (float sign : {-1.f, 1.f}) {
        check(world::protectedFlight(bridge.x, bridge.z + sign * skyway::quiet_radius_m),
              "Missing protection at approach boundary");
    }
    check(!world::protectedFlight(0, 0), "Training field inside the quiet area");
    const auto frame = world::tampa::section(0);
    const auto eye = bridge + glm::vec3(0, bridge_facts::height_m, 0);
    const auto deck = world::raycast(eye, {0, -1, 0}, bridge_facts::height_m);
    check(deck && deck->normal.y > .99f && deck->position.y > bridge_facts::clearance_m, "Deck ray missed");
    const auto underside = world::raycast(bridge + glm::vec3(0, 1, 0), {0,1,0}, bridge_facts::height_m);
    check(underside && std::abs(underside->position.y - bridge_facts::clearance_m) < .12f, "Channel clearance");
    const auto under = bridge + glm::vec3(0, bridge_facts::clearance_m * .5f, 0);
    const auto across = frame.right * bridge_layout::width_m;
    check(!world::obstacle(under - across, under + across), "Channel closed below span");
    const auto firstPier = world::tampa::section(-world::tampa::halfSpan);
    const auto secondPier = world::tampa::section(world::tampa::halfSpan);
    check(std::abs(glm::distance(firstPier.at, secondPier.at) - bridge_facts::main_span_m) < .05f, "Span length");
    for (const auto& pier : {firstPier, secondPier}) {
        const auto head = bridge + pier.site(0, bridge_facts::height_m - 1);
        check(world::obstacle(head - across, head + across), "Pylon missed");
        check(!world::obstacle(head - across + glm::vec3(0,2,0), head + across + glm::vec3(0,2,0)),
              "Air above pylon obstructed");
    }
    int cables = 0;
    world::tampa::stays([&](glm::vec3 a, glm::vec3 z) {
        const auto p = bridge + (a + z) * .5f;
        check(world::obstacle(p - frame.right, p + frame.right), "Stay absent from sweep");
        ++cables;
    });
    check(cables == int(bridge_layout::stay_count) * 4, "Incorrect stay count");
    for (const auto& field : world::tampa::stations()) {
        const auto p = field.at + bridge;
        check(world::protectedFlight(p.x, p.z), "Unprotected approach");
        check(std::abs(glm::dot(field.right, field.along)) < 1e-5f, "Invalid deck frame");
        namespace roof=world::tampa::soffit;
        const auto rim=roof::section(field.s);
        check(rim.front()==glm::vec2(roof::width,0),"Road edge separated from deck");
        float underside=field.at.y;
        for (std::size_t i=0;i<rim.size();++i) {
            const auto across=rim[i].x,drop=rim[i].y;
            const auto mirror=rim[rim.size()-1-i];
            check(across==-mirror.x && drop==mirror.y,"Off-center box section");
            check(i==0 || (across<=rim[i-1].x && rim[i]!=rim[i-1]),"Folded deck");
            check(drop<=0 && drop>=-world::tampa::deckDepth(field.s),"Concrete outside the swept deck");
            underside=std::min(underside,field.at.y+drop);
        }
        if (std::abs(field.s)<=world::tampa::halfSpan) {
            check(std::abs(underside-bridge_facts::clearance_m)<.001f,"Channel clearance changed");
            check(rim[roof::half-1].y==rim[roof::outerToe].y,"Split high span");
        }
        if (std::abs(field.s)>=roof::shoulder+bridge_layout::low_step_m) {
            check(rim[roof::half-1].y>rim[roof::outerToe].y,"Missing paired approach boxes");
            check(rim[roof::outerToe].x>bridge_details::lower_offset_m && rim[roof::innerToe].x<bridge_details::lower_offset_m,
                  "Low boxes detached from supports");
        }
    }
    fishingPiers(bridge);
    causeways(bridge);
    const auto city = world::tampa::city();
    waterfront(city);
    planted(world::urban::bay::crowns,world::tampa::river::gardens());
    planted(world::urban::inland::crowns,world::eola::trees());
    const auto& reeds=world::eola::trees().reeds;
    check(!reeds.empty(),"Missing lakeside reeds");
    for (const auto& reed : reeds) {
        const auto edge=world::eola::offset(world::detail::xz(reed));
        check(edge>0 && edge<eola_garden::vine_m,"Reeds left the damp margin");
        check(reed.y<world::eola::profile(edge),"Reeds are suspended above the bank");
        const auto bearing=std::atan2(reed.z,reed.x)-glm::radians(eola_site::quay_deg);
        check(std::abs(std::remainder(bearing,world::detail::turn))>=lake_walk::skip_rad,
              "Reeds encroach on the western landing");
    }
    const auto& lots = world::urban::downtown();
    skyline(city,lots,district::reserve_m,tampa_facts::tallest_ft);
    const auto& lake = world::urban::lakefront();
    skyline(world::eola::reference,lake,central::reserve_m,orlando_facts::tallest_ft);
    for (const auto& site : lake) {
        for (float x : {-.5f,.5f}) for (float z : {-.5f,.5f}) {
            const auto corner=site.at(site.lot.size*glm::vec2(x,z),0);
            const auto distance=world::eola::offset(world::detail::xz(corner));
            check(distance > central::park_clear_m,"Urban footprint extends into park");
        }
    }
    const auto& ridge = lots.front();
    const auto away = glm::vec2(.35f * ridge.lot.size.x, 0);
    const auto above = city + ridge.at(away, ridge.roof() - 1);
    check(!world::obstacle(above,above), "Peaked roof treated as a rectangular prism");
    const auto& forest = world::woodland::forest();
    const world::woodland::Grid vegetation(forest);
    const glm::vec3 high(0, 150, 0);
    check(!forest.trees.empty() && !forest.palms.empty(), "Forest plan is empty");
    for (const auto& tree : forest.trees) {
        const auto center = tree.base + glm::vec3(0, tree.height*canopy::shoulder, 0);
        check(world::obstacle(center,center), "Crown absent from terrain sweep");
        const auto hit = world::raycast(tree.base+high, {0,-1,0}, high.y);
        check(hit && hit->position.y >= center.y && hit->normal.y >= 0, "Overhead canopy ray missed");
    }
    for (const auto& palm : forest.palms) {
        const auto p = palm.trunk(.5f);
        check(world::obstacle(p,p), "Palm stem absent from sweep");
        check(world::obstacle(palm.crown(),palm.crown()), "Palm crown absent from sweep");
    }
    for (float offset : {-runway::width_m,0.f,runway::width_m}) {
        const glm::vec3 start(offset,runway::center.y,runway::approach.z);
        check(!vegetation.trace(start,{0,0,-1},runway::approach.z*2,runway::width_m),
              "Forest intrudes into the approach corridor");
    }
    const auto center = runway::center;
    const float edge = center.x + .5f * runway::width_m;
    check(world::onRunway(edge, center.z) && !world::onRunway(edge + .01f, center.z), "Incorrect runway width");
    check(world::height(center.x, center.z + runway::spawn_south_m) == center.y, "Ungrounded start");
    check(!world::onRunway(runway::approach.x, runway::approach.z), "Approach inside runway");
    for (int i = 0; i < int(airfield::segments); ++i) {
        const auto p = world::loofah::shore(2.f * std::numbers::pi_v<float> * float(i) / airfield::segments);
        check(std::abs(world::loofah::radius(p.x, p.y) - 1.f) < 1e-5f, "Shoreline mismatch");
        check(std::abs(world::height(p.x, p.y)) < .001f, "Shore does not meet water");
    }
    const glm::vec3 fore(0, 0, runway::length_m * .5f);
    check(!world::obstacle(center + fore, center - fore, runway::width_m * .5f), "Runway hit static scenery");
    check(world::blocked(center + fore, center - fore), "Ground contact lost");
    const auto tower = center + airfield::tower_base + glm::vec3(0, airfield::tower_height_m * .5f, 0);
    const glm::vec3 crossing(airfield::tower_span_m * 2, 0, 0);
    check(world::obstacle(tower - crossing, tower + crossing), "Swept crossing missed tower");
    check(!world::obstacle(tower - crossing, tower - crossing), "Distant point hit tower");
    const auto dish = center + cladding::dish + glm::vec3(0, cladding::dish_height_m, 0);
    check(world::obstacle(dish-crossing,dish+crossing), "Radio dish missed by sweep");
    const auto chart = world::chart();
    constexpr auto width = int(chart_settings::pixels);
    check(chart.size() == width * width * 4, "Chart size");
    const auto uv = world::mapUV(center);
    const auto texel = (int(uv.y * width) * width + int(uv.x * width)) * 4;
    check(chart[texel] == chart_palette::coast.r && chart[texel + 3] == 255, "Fort missing from chart");
    std::cout << all.size() << " chart locations, " << world::theaters().size() << " theater frames\n";
}
