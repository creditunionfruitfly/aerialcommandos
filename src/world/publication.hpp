#pragma once

#include "rings.hpp"
#include "terrain.hpp"
#include "tile_lod.hpp"
#include <algorithm>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace world {
// Only a newly resident or evicted grid can change an otherwise identical
// patch. A nearby grid can change its neighbor's feather, and an edge vertex
// can interpolate from a coarser sample just outside the patch.
class Publication {
    std::uint32_t revision_{};
    std::vector<std::uint8_t> resident_, waiting_;
    std::vector<std::size_t> selected_;
    bool pending_{};

    static bool touches(const Patch& patch, const storage::Spec& tile) {
        if (tile.ring==storage::Ring::base) return true;
        const double feather=tile.ring==storage::Ring::region ? tile_lod::region_blend_m : tile_lod::theater_blend_m;
        const double margin=feather+std::ranges::max(patch.edges);
        const auto start=patch.point(0,0);
        return start.east<=tile.east()+margin && start.east+patch.width()>=tile.west-margin &&
               start.north>=tile.south()-margin && start.north-patch.width()<=tile.north+margin;
    }

    void delivery(std::span<const Patch> next) {
        revision_=atlas().revision();
        std::size_t index=0;
        for (const auto& tile : storage::catalog()) {
            auto& present=resident_[index++];
            const bool found=atlas().contains(tile);
            if (present==found) continue;
            present=std::uint8_t(found);
            for (std::size_t i=0;i<next.size();++i) {
                if (!next[i].step || !touches(next[i],tile)) continue;
                waiting_[i]=1;
                pending_=true;
            }
        }
    }

public:
    void reset(std::size_t slots) {
        revision_=atlas().revision();
        resident_.clear();
        for (const auto& tile : storage::catalog())
            resident_.push_back(std::uint8_t(atlas().contains(tile)));
        waiting_.assign(slots,0);
        pending_=false;
        selected_.clear();
        selected_.reserve(slots);
    }

    std::span<const std::size_t> updates(std::span<const Patch> shown, std::span<const Patch> next,
                                         bool moving, Projected eye) {
        if (shown.size()!=waiting_.size() || next.size()!=waiting_.size())
            throw std::logic_error("Terrain pool changed size");
        selected_.clear();
        if (revision_!=atlas().revision()) delivery(next);
        // Keep a split or merge and its stitched edges together. Reserve only
        // unused capacity for a tile that arrived on the same frame.
        unsigned left=unsigned(tile_lod::uploads_per_frame);
        if (moving) {
            for (std::size_t i=0;i<next.size();++i) {
                if (shown[i]==next[i]) continue;
                selected_.push_back(i);
                waiting_[i]=0;
                if (next[i].step && left) --left;
            }
        }
        // Slot numbers depend on the previous flight. On a jump the ground
        // directly below the aircraft could otherwise wait for every distant
        // patch to update first. Choose only the closest available patches,
        // without allocating a sorted queue or increasing the upload budget.
        while (pending_ && left) {
            std::size_t nearest=next.size();
            double best=0;
            for (std::size_t i=0;i<waiting_.size();++i) {
                if (!waiting_[i]) continue;
                const auto center=next[i].point(int(tile_lod::patch_cells)/2,int(tile_lod::patch_cells)/2);
                const auto x=center.east-eye.east, z=center.north-eye.north;
                const auto distance=x*x+z*z;
                if (nearest==next.size() || distance<best) {
                    nearest=i;
                    best=distance;
                }
            }
            if (nearest==next.size()) {
                pending_=false;
                break;
            }
            selected_.push_back(nearest);
            waiting_[nearest]=0;
            --left;
        }
        return selected_;
    }
};
} // namespace world
