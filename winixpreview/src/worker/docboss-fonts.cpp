// SPDX-License-Identifier: GPL-3.0-or-later
#include <fontconfig/fontconfig.h>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string_view>
#include <vector>

namespace {
struct SystemFontIndex {
    std::unique_ptr<FcFontSet, decltype(&FcFontSetDestroy)> fontSet{nullptr, FcFontSetDestroy};
    std::map<std::string_view, std::map<std::uint32_t, const FcCharSet *>> coverage;
    std::vector<const char *> paths;

    SystemFontIndex()
    {
        const std::unique_ptr<FcPattern, decltype(&FcPatternDestroy)> pattern(FcPatternCreate(), FcPatternDestroy);
        const std::unique_ptr<FcObjectSet, decltype(&FcObjectSetDestroy)> objects(
            FcObjectSetBuild(FC_FILE, FC_INDEX, FC_CHARSET, static_cast<const char *>(nullptr)), FcObjectSetDestroy);
        if (!pattern || !objects) {
            return;
        }
        fontSet.reset(FcFontList(nullptr, pattern.get(), objects.get()));
        if (!fontSet) {
            return;
        }
        for (int entry = 0; entry < fontSet->nfont; ++entry) {
            const auto *font = fontSet->fonts[entry];
            FcChar8 *file = nullptr;
            int index = 0;
            FcCharSet *charset = nullptr;
            if (FcPatternGetString(font, FC_FILE, 0, &file) != FcResultMatch
                || FcPatternGetInteger(font, FC_INDEX, 0, &index) != FcResultMatch
                || FcPatternGetCharSet(font, FC_CHARSET, 0, &charset) != FcResultMatch
                || !file || file[0] != '/' || !charset || index < 0) {
                continue;
            }
            // Fontconfig encodes named instances above the face index.
            coverage[reinterpret_cast<const char *>(file)].try_emplace(static_cast<std::uint32_t>(index) & 0xffffU, charset);
        }
        paths.reserve(coverage.size());
        for (const auto &entry : coverage) {
            paths.push_back(entry.first.data());
        }
    }
};

const SystemFontIndex &systemFonts()
{
    static const SystemFontIndex index;
    return index;
}
}

extern "C" std::size_t winixpreview_docboss_font_count()
{
    return systemFonts().paths.size();
}

extern "C" const char *winixpreview_docboss_font_path(std::size_t index)
{
    return systemFonts().paths[index];
}

extern "C" bool winixpreview_docboss_font_covers(const std::uint8_t *path, std::size_t length,
    std::uint32_t index, std::uint32_t character)
{
    const auto &coverage = systemFonts().coverage;
    const auto file = coverage.find(std::string_view(reinterpret_cast<const char *>(path), length));
    if (file == coverage.end()) {
        return false;
    }
    const auto face = file->second.find(index);
    return face != file->second.end() && FcCharSetHasChar(face->second, character);
}
