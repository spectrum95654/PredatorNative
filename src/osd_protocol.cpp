#include "predator/osd_protocol.hpp"
#include <stdexcept>
namespace predator {
OsdState profile_osd(Profile p){if(static_cast<unsigned>(p)>4)throw std::invalid_argument("Profile");return static_cast<OsdState>(p);}
const wchar_t* osd_filename(OsdState s){static const wchar_t* names[]={L"Perfil_Turbo.png",L"Perfil_Rendimiento.png",L"Perfil_Equilibrado.png",L"Perfil_Silencioso.png",L"Perfil_Eco.png",L"BloqMayus_Activado.png",L"BloqMayus_Desactivado.png",L"BloqNum_Activado.png",L"BloqNum_Desactivado.png",L"Microfono_Silenciado.png",L"Microfono_Habilitado.png",L"Touchpad_Deshabilitado.png",L"Touchpad_Habilitado.png"};auto i=static_cast<unsigned>(s);if(i>=13)throw std::invalid_argument("OSD state");return names[i];}
std::wstring osd_size_folder(unsigned dpi){static constexpr unsigned d[]={96,120,144,192,240,288,336};static const wchar_t* s[]={L"178x128",L"223x160",L"267x192",L"356x256",L"445x320",L"534x384",L"623x448"};unsigned best=0;for(unsigned i=1;i<7;++i){auto delta=[&](unsigned n){return n>dpi?n-dpi:dpi-n;};if(delta(d[i])<delta(d[best]))best=i;}return s[best];}
}
