#pragma once
// Geometría vectorial compartida de perfiles e indicadores.
// Canvas: line, path, curve, circle, rounded (misma API que IconCanvas).
// Coordenadas 48x48; grosor recomendado 3, extremos y uniones redondeados.
namespace predator_icons {
constexpr int grid = 48;
constexpr int stroke = 3;
// Orden de la interfaz: Eco, Silencioso, Equilibrado, Rendimiento, Turbo.
template<class Canvas> void profile(Canvas& c, int index) {
 switch(index) {
 case 0: // bateria y hoja
  c.path({{24,8},{24,4},{14,4},{14,8}});
  c.curve(32,19,{{32,15},{32,8},{28,8}});
  c.curve(28,8,{{22,8},{8,8},{7,8}});
  c.curve(7,8,{{3,8},{3,11},{3,14}});
  c.line(3,14,3,32); c.curve(3,32,{{3,36},{5,38},{9,38}});
  c.line(9,38,19,38);
  c.line(10,21,10,31); c.line(16,24,16,31);
  c.curve(23,39,{{20,24},{34,23},{44,19},{44,32},{36,43},{23,39}});
  c.curve(20,45,{{24,38},{29,33},{36,29}}); break;
 case 1: // luna y estrellas en marco octogonal
  c.path({{14,4},{34,4},{44,14},{44,34},{34,44},{14,44},{4,34},{4,14},{14,4}});
  c.curve(27,12,{{10,11},{8,34},{24,36},{31,37},{36,31},{36,27},{27,32},{17,21},{27,12}});
  c.path({{34,11},{35,15},{39,16},{35,17},{34,21},{33,17},{29,16},{33,15},{34,11}}); break;
 case 2: // dos triangulos invertidos, separados para tamaños pequenos
  c.path({{5,8},{43,8},{24,25},{5,8}});
  c.path({{5,23},{12,23}}); c.path({{36,23},{43,23},{24,42},{5,23}}); break;
 case 3: // velocimetro y lineas de velocidad
  c.curve(19,39,{{7,26},{15,8},{30,8},{44,8},{49,27},{39,39}});
  c.line(30,12,30,16); c.line(19,17,22,20); c.line(40,17,37,20);
  c.line(30,28,39,18); c.circle(30,28,1);
  c.line(3,18,10,18); c.line(2,25,9,25); c.line(5,32,12,32); break;
 case 4: // turbina con seis aspas y lineas de velocidad
  c.curve(19,41,{{8,32},{10,12},{24,7},{40,1},{49,17},{44,31},{43,36},{40,39},{37,41}});
  c.circle(30,24,3);
  c.curve(30,20,{{22,15},{22,11},{28,10},{34,10},{36,15},{33,21}});
  c.curve(34,22,{{41,17},{44,22},{41,27},{39,31},{35,30},{34,27}});
  c.curve(32,28,{{36,34},{32,38},{27,37},{23,36},{24,31},{28,28}});
  c.curve(26,24,{{19,28},{16,24},{18,20},{20,16},{24,18},{27,21}});
  c.line(3,17,9,17); c.line(2,24,8,24); c.line(4,31,10,31); break;
 default: break;
 }
}
// Orden OSD v0.5.69: Turbo..Eco, Caps on/off, Num on/off,
// microfono silenciado/activo, touchpad desactivado/activo.
template<class Canvas> void osd(Canvas& c, int state) {
 if(state>=0 && state<5){profile(c,4-state);return;}
 if(state>=5 && state<=8){
  const bool locked=state==5||state==7;
  c.rounded(9,20,39,43,5);
  if(locked) c.curve(15,20,{{15,14},{15,5},{24,5},{33,5},{33,14},{33,20}});
  else c.curve(15,20,{{15,14},{15,5},{24,5},{33,5},{33,11},{33,14}});
  if(state<=6){c.path({{17,37},{24,25},{31,37}}); c.line(20,33,28,33);}
  else {c.path({{20,28},{24,25},{24,37}});c.line(19,37,29,37);}
  return;
 }
 if(state==9||state==10){
  c.rounded(18,5,30,27,12); c.curve(11,21,{{11,40},{37,40},{37,21}});
  c.line(24,36,24,43);c.line(16,43,32,43);
 }else if(state==11||state==12){
  c.rounded(5,8,43,40,7);c.line(5,32,43,32);c.line(24,32,24,40);
 }
 if(state==9||state==11)c.line(4,4,44,44);
}
} // namespace predator_icons
