#include "battery_osd.hpp"

namespace battery_osd {
const wchar_t *name(Source source) {
    if (source == Source::Charger)
        return predator::power_source_name(predator::PowerSource::AC);
    if (source == Source::UsbPd)
        return predator::power_source_name(predator::PowerSource::UsbPd);
    if (source == Source::Battery)
        return L"En batería";
    return L"Cargador"; // conectado, pero el EC no confirmó el tipo
}
}
