#include "spatial_audio_model.hpp"
#include <iostream>
using namespace spatial_audio;
int main(){
 Settings s{};Descriptor d{};GuidBytes original{1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
 put(s,0,1);put(s,12,original);put(s,28,original);put(s,44,original);put(s,60,1);
 std::memcpy(d.data()+0x300,sonic.data(),sonic.size());std::uint32_t one=1;for(auto offset:{0x310,0x314,0x318})std::memcpy(d.data()+offset,&one,4);
 if(!eligible(d)||!simple_active(s,original)||simple_active(s,sonic))return 1;
 auto target=activate(s,d);if(!simple_active(target,sonic)||guid(target,44)!=original||word(target,4)!=1||word(target,8)!=1||word(target,68)!=1||word(target,60)!=1)return 2;
 auto off=deactivate(target);if(word(off,0)!=0||guid(off,12)!=none||word(off,68)!=0||guid(off,28)!=sonic)return 3;
 // Windows, not the application, normalizes the configured GUID on OFF.
 if(simple_off(off,none))return 4;put(off,28,none);if(!simple_off(off,none))return 5;
 put(off,64,1);if(simple_off(off,none))return 6;
 std::uint32_t zero=0;std::memcpy(d.data()+0x310,&zero,4);if(eligible(d))return 7;
 std::cout<<"Spatial audio byte model OK\n";return 0;
}
