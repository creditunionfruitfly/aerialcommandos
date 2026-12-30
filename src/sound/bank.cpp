#include "bank.hpp"
#include "sim/campaign.hpp"

#include <algorithm>
#include <cstring>
#include <utility>
#include <vector>

namespace audio {
#ifdef __EMSCRIPTEN__
void Bank::Entry::close() {
    if(request)emscripten_fetch_close(std::exchange(request,nullptr));
    finished=false;
}
#endif

Bank::~Bank() {
#ifdef __EMSCRIPTEN__
    for(auto& item:entries)item.close();
#endif
}

void Bank::select(Mixer& mixer,int mission) {
    const unsigned wanted=mission>=sim::campaign::swans&&mission<=sim::campaign::last?1u<<mission:0u;
    for(std::size_t i=0;i<entries.size();++i) {
        const auto& file=radio::bank[i];
        auto& item=entries[i];
        if(!(file.missions&wanted)) {
#ifdef __EMSCRIPTEN__
            item.close();
#endif
            if(item.clip)(void)mixer.unload(item.clip);
            item={};
            continue;
        }
        if(item.clip&&!item.failed)continue;
        if(item.clip) {
            (void)mixer.unload(item.clip);
            item.clip={};
        }
#ifdef __EMSCRIPTEN__
        if(item.request)continue;
        emscripten_fetch_attr_t request{};
        emscripten_fetch_attr_init(&request);
        std::memcpy(request.requestMethod,"GET",4);
        request.attributes=EMSCRIPTEN_FETCH_LOAD_TO_MEMORY;
        request.userData=&item;
        request.onsuccess=request.onerror=[](emscripten_fetch_t* transfer) {
            static_cast<Entry*>(transfer->userData)->finished=true;
        };
        item.request=emscripten_fetch(&request,file.url);
        item.failed=!item.request;
#else
        item.clip=mixer.load(file.name);
        item.failed=!item.clip;
#endif
    }
}

void Bank::update(Mixer& mixer) {
    for(std::size_t i=0;i<entries.size();++i) {
        auto& item=entries[i];
#ifdef __EMSCRIPTEN__
        if(item.finished) {
            const auto& file=radio::bank[i];
            const auto* transfer=item.request;
            if(transfer&&transfer->status==200&&transfer->numBytes==file.bytes&&transfer->data) {
                std::vector<std::byte> bytes(file.bytes);
                std::memcpy(bytes.data(),transfer->data,file.bytes);
                item.clip=mixer.load(file.name,std::move(bytes));
            }
            item.close();
            item.failed=!item.clip;
        }
#endif
        if(item.clip&&!item.failed&&mixer.info(item.clip).stage==engine::sound::Info::Stage::failed)
            item.failed=true;
    }
}

bool Bank::ready(Mixer& mixer,std::string_view name) const {
    for(std::size_t i=0;i<entries.size();++i)if(name==radio::bank[i].name) {
        const auto& item=entries[i];
        return item.clip&&!item.failed&&mixer.info(item.clip).stage==engine::sound::Info::Stage::ready;
    }
    return true; // Fort Loofah assets use the normal lazy play path.
}

int Bank::failed() const {
    return int(std::count_if(entries.begin(),entries.end(),[](const auto& item){return item.failed;}));
}
} // namespace audio
