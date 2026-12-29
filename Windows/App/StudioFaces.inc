// Included after Studio::Coat. The same three-entry cache per channel
// services all coats on this render thread. No rasters in the undo history.
struct Studio::FaceCache {
    struct Entry {
        FaceFrame::Paper drawing;
        Ref<ID3D11ShaderResourceView> image;
        uint64_t used = 0;
    };
    std::array<std::array<Entry, 3>, FaceArt::Count> recent{};
    uint64_t clock = 0;
    ID3D11ShaderResourceView *image(ID3D11Device *device, int channel, const FaceFrame &frame) {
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
        vector<uint8_t> rgba;
        if (!frame.raster(channel, rgba)) return nullptr;
        D3D11_SUBRESOURCE_DATA data{rgba.data(), UINT(size.wide * 4), 0};
        const auto canvas = texture(device, size, DXGI_FORMAT_R8G8B8A8_UNORM, 1,
                                    D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_IMMUTABLE, &data);
        if (!canvas || FAILED(device->CreateShaderResourceView(canvas.get(), nullptr, oldest->image.put()))) return nullptr;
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
            textures[i] = image(device, i, frames[selected]);
            if (!textures[i]) return false;
            if (!pinned && sample.automatic) v.featureFlags[3] |= 1u << i;
        }
        v.featureFlags[2] = c.inkFeatures;
        context->PSSetShaderResources(3, FaceArt::Count, textures);
        return true;
    }
};
