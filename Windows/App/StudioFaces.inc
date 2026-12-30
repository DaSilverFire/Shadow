// Three recent frames per live actor in each channel. These slots fill on
// demand, independently from the paint undo history. Once full, even a long
// timeline can replace a frame without creating another texture or view.
struct Studio::FaceCache {
    struct Entry {
        FaceFrame::Paper drawing;
        Ref<ID3D11Texture2D> canvas;
        Ref<ID3D11ShaderResourceView> image;
        uint64_t used = 0;
    };
    std::array<std::array<Entry, 3 * SCLivePetLimit>, FaceArt::Count> recent{};
    vector<uint8_t> rgba;
    uint64_t clock = 0, rasters = 0;
    ID3D11ShaderResourceView *image(ID3D11Device *device, ID3D11DeviceContext *context,
                                   int channel, const FaceFrame &frame) {
        auto &cache = recent[channel];
        auto *oldest = &cache[0];
        for (auto &entry : cache) {
            if (entry.image && entry.drawing == frame.drawing) {
                entry.used = ++clock;
                return entry.image.get();
            }
            if (entry.used < oldest->used) oldest = &entry;
        }
        const auto size = FaceArt::dimensions[channel];
        if (!frame.raster(channel, rgba)) return nullptr;
        if (!oldest->image) {
            oldest->canvas = texture(device, size, DXGI_FORMAT_R8G8B8A8_UNORM, 1, D3D11_BIND_SHADER_RESOURCE);
            if (!oldest->canvas ||
                FAILED(device->CreateShaderResourceView(oldest->canvas.get(), nullptr, oldest->image.put())))
                return nullptr;
        }
        context->UpdateSubresource(oldest->canvas.get(), 0, nullptr, rgba.data(), UINT(size.wide * 4), 0);
        ++rasters;
        oldest->drawing = frame.drawing;
        oldest->used = ++clock;
        return oldest->image.get();
    }
    bool bind(ID3D11Device *device, ID3D11DeviceContext *context, const Coat &c, const SCPortrait &p, View &v,
              FrameSelection pin) {
        ID3D11ShaderResourceView *textures[FaceArt::Count]{};
        for (int i = 0; i < FaceArt::Count; ++i) {
            if (!(c.inkFeatures & (1u << i))) continue;
            const auto &frames = c.design->expressions.frames[i];
            const auto &keys = c.trackKeys[i];
            const bool pinned = pin.channel == i && pin.index >= 0 && size_t(pin.index) < frames.size();
            const auto sample = sc_expression_sample(&p, keys.data(), int(keys.size()));
            const int selected = pinned ? pin.index : sample.frame;
            if (selected < 0 || selected >= int(frames.size())) return false;
            textures[i] = image(device, context, i, frames[selected]);
            if (!textures[i]) return false;
            if (!pinned && sample.automatic) v.featureFlags[3] |= 1u << i;
        }
        v.featureFlags[2] = c.inkFeatures;
        context->PSSetShaderResources(3, FaceArt::Count, textures);
        return true;
    }
};
