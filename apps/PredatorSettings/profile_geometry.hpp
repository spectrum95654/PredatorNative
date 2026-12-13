#pragma once
// Shared U performance icons and H special-key OSD. 48-unit coordinates.
namespace predator_icons {
constexpr int grid=48,stroke=3;
template<class Canvas> void profile(Canvas& c,int index){switch(index){
case 0:c.curve(10,34,{{2,12},{24,10},{42,5},{42,26},{34,42},{14,37}});c.line(5,43,33,15);c.line(17,31,16,19);c.line(25,23,35,23);break;
case 1:c.curve(24,3,{{9,3},{0,17},{4,30},{9,46},{32,48},{45,31},{28,36},{14,19},{24,3}});c.solid({{36,4},{38,10},{44,12},{38,14},{36,20},{34,14},{28,12},{34,10}});break;
case 2:c.path({{24,3},{44,14},{44,34},{24,45},{4,34},{4,14},{24,3}});c.line(13,19,35,19);c.line(13,29,35,29);break;
case 3:c.path({{28,3},{5,27},{21,27},{17,45},{44,19},{28,19},{28,3}});c.line(4,8,15,8);c.line(2,15,9,15);break;
case 4:c.path({{13,26},{13,15}});c.curve(13,15,{{20,7},{31,3},{40,3},{40,13},{35,23},{27,29}});c.line(27,29,13,26);c.path({{13,15},{4,19},{2,29},{13,29}});c.path({{27,29},{24,39},{14,43},{15,30}});c.circle(29,14,4);c.line(8,34,2,40);c.line(12,39,6,45);c.line(5,31,1,35);break;
}}
template<class Canvas> void osd(Canvas& c,int state){
 if(state>=0&&state<5){profile(c,4-state);return;}
 if(state>=5&&state<=8){bool locked=state==5||state==7;c.rounded(7,19,41,45,10);c.line(14,19,14,12);c.curve(14,12,{{14,0},{34,0},{34,12}});if(locked)c.line(34,12,34,19);if(state<=6){c.path({{17,38},{24,25},{31,38}});c.line(20,33,28,33);}else{c.path({{20,29},{24,25},{24,38}});c.line(19,38,29,38);}return;}
 if(state==9||state==10){c.rounded(17,3,31,29,14);c.line(10,21,10,25);c.curve(10,25,{{10,43},{38,43},{38,25}});c.line(38,25,38,21);c.line(24,39,24,45);c.line(16,45,32,45);c.line(18,12,23,12);c.line(18,18,23,18);}
 else if(state==11||state==12){c.rounded(3,6,45,42,10);if(state==12)c.rounded(7,10,41,32,4);else{for(int x=8;x<40;x+=6){c.line(x,10,x+3,10);c.line(x,32,x+3,32);}for(int y=12;y<31;y+=6){c.line(7,y,7,y+3);c.line(41,y,41,y+3);}}c.line(3,36,45,36);c.line(24,36,24,42);}
 if(state==9||state==11)c.slash();
}
} // namespace predator_icons
