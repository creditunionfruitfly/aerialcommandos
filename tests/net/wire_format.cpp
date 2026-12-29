#include "net/protocol/packets.hpp"
#include "net/transport/connection.hpp"
#include <cmath>
#include <limits>

int main() {
    using namespace net::protocol;
    constexpr Header h{Type::input, 42, 0, 130, 99, 0x89abcdef};
    Packet p{.header=h, .count=3};
    p.samples[0] = {{-1.f,.64f,.2f,1.f,true,true,-1,1,true}, true,false,true,true,false};
    const auto bytes = encode(p);
    if (!bytes || bytes->size()!=35 || bytes->at(12)!=0xef || bytes->at(15)!=0x89) return 1;
    auto read = decode(*bytes,42,130,65535);
    if (!read || read->header!=h || !read->samples[0].orange || read->samples[0].missile ||
        read->samples[0].axes.flaps!=-1 || read->samples[0].axes.trim!=1 ||
        std::abs(read->samples[0].axes.roll-.64f)>.004f) return 2;
    if (decode(*bytes,41,130,{}) || decode(*bytes,42,130,0) || decode(*bytes,42,130,1) ||
        decode(*bytes,42,190,{}) || decode(*bytes,42,123,{}) || newer(0,32768)) return 3;
    for (std::size_t i=0; i<bytes->size(); ++i)
        if (decode(std::span(*bytes).first(i),42,130,{})) return 4;
    for (unsigned i : {0u,1u,16u,17u,22u}) {
        auto bad = *bytes;
        bad[i]=128;
        if (decode(bad,42,130,{})) return 5;
    }
    p.samples[1].axes.trim=std::numeric_limits<int>::min();
    if (encode(p)) return 6;
    p.samples[1].axes={.land=true};
    if (encode(p)) return 7;
    net::Offline off;
    if (off.connect("local")!=net::Result::disabled || off.sendRealtime(*bytes)!=net::Result::disabled ||
        off.sendControl(*bytes)!=net::Result::disabled || off.receive(net::Lane::realtime,*bytes)) return 8;
    return 0;
}
