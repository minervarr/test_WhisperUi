// Windows capture devices (not compiled here): WASAPI and direct USB. See doc_WhisperUi/WINDOWS_RECIPE.tex.
#include "core/audio/capture.h"
#include "core/audio/capture_backends.h"

namespace audio::detail {

std::vector<CaptureDeviceInfo> platform_devices()
{
    std::vector<CaptureDeviceInfo> out;
    for (auto & d : enumerate_wasapi()) out.push_back(std::move(d));
    for (auto & d : enumerate_usb()) out.push_back(std::move(d));
    return out;
}

std::unique_ptr<CaptureBackend> platform_capture(const CaptureDeviceInfo & dev)
{
    switch (dev.kind) {
        case BackendKind::Wasapi: return make_wasapi(dev.id);
        case BackendKind::Usb:    return make_usb(dev.id);
        default: return nullptr;
    }
}

} // namespace audio::detail
