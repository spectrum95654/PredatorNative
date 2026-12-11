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
 case 0: // Hoja
  c.curve(10,38,{{2,30},{8,16},{20,12},{28,10},{36,10},{42,6},{42,24},{36,38},{24,40},{18,42},{14,42},{10,38}});c.curve(6,44,{{14,34},{22,26},{32,20}}); break;
 case 1: // Luna
  c.curve(40,32,{{32,46},{14,46},{6,32},{0,20},{8,8},{20,6},{14,16},{18,26},{26,30},{30,34},{36,34},{40,32}}); break;
 case 2: // dos triángulos invertidos, separados para tamaños pequeños
  c.path({{5,8},{43,8},{24,25},{5,8}});
  c.path({{5,23},{12,23}}); c.path({{36,23},{43,23},{24,42},{5,23}}); break;
 case 3: c.path({{26,4},{8,26},{22,26},{20,44},{40,20},{26,20},{26,4}}); break;
 case 4: // Llama
  c.curve(24,4,{{24,14},{40,20},{40,30},{40,40},{32,44},{24,44},{12,44},{6,36},{8,28},{10,20},{16,18},{18,12},{18,20},{22,20},{24,16},{26,12},{24,8},{24,4}});
  c.curve(24,26,{{26,32},{32,34},{30,38},{28,44},{18,44},{18,38},{18,34},{22,32},{24,26}}); break;
 default: break;
 }
}
// Orden de OsdState: perfiles, bloqueo de mayúsculas y numérico,
// micrófono silenciado/activo y panel táctil desactivado/activo.
template<class Canvas> void osd(Canvas& c, int state) {
 if(state>=0 && state<5){profile(c,4-state);return;}
 if(state>=5 && state<=8){
  const bool locked=state==5||state==7;
  c.rounded(9,20,39,43,5);
  if(locked) c.curve(15,20,{{15,14},{15,5},{24,5},{33,5},{33,14},{33,20}});
  else {c.curve(15,20,{{15,12},{15,5},{24,5},{33,5},{33,10},{33,12}}); c.line(33,12,33,14);}
  if(state==5){c.path({{17,37},{24,25},{31,37}}); c.line(20,33,28,33);}
  else if(state==6){c.curve(29,30,{{26,26},{18,27},{18,33},{18,39},{25,40},{29,35}});c.line(29,27,29,39);}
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
