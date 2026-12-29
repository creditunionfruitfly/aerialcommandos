#include "platform/shortcut.hpp"
#include <cstdlib>

int main() {
    using platform::Shortcut;
    unsigned flags=19, writes=0;
    const auto write=[&](unsigned next) {flags=next;++writes;return true;};
    Shortcut guard(2);
    const auto require=[](bool good){if(!good)std::abort();};
    require(guard.update(false,false,flags,write)&&writes==0);
    require(guard.update(true,true,flags,write)&&writes==0);
    require(guard.update(true,false,17,write)&&writes==0);
    require(!guard.update(true,false,flags,[](unsigned){return false;}));
    require(guard.update(false,false,flags,write)&&writes==0);
    require(guard.update(true,false,flags,write)&&flags==17&&writes==1);
    require(guard.update(true,false,flags,write)&&writes==1);
    // Preserve another setting changed while the game has focus.
    flags|=8;
    require(!guard.update(false,false,flags,[](unsigned){return false;}));
    require(guard.update(false,false,flags,write)&&flags==27&&writes==2);
    require(guard.update(true,false,flags,write)&&flags==25&&writes==3);
    // The helper uses the same transition if its parent exits unexpectedly.
    require(guard.update(false,true,flags,write)&&flags==27&&writes==4);
    require(guard.update(false,true,flags,write)&&writes==4);
}
