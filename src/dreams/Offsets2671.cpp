#include "Offsets2671.hpp"

#include <cctype>
#include <cstdio>
#include <cstring>

#ifdef __ANDROID__
#include <elf.h>
#include <link.h>
#endif

namespace dreams::offsets {

bool verifyBuildIdHex(std::string_view actualHex) {
    if (actualHex.size() != kExpectedBuildId.size()) {
        return false;
    }
    for (size_t i = 0; i < kExpectedBuildId.size(); ++i) {
        unsigned char a = static_cast<unsigned char>(actualHex[i]);
        unsigned char b = static_cast<unsigned char>(kExpectedBuildId[i]);
        if (std::tolower(a) != std::tolower(b)) {
            return false;
        }
    }
    return true;
}

LoadedBinaryInfo inspectLoadedLibMinecraftPe() {
    LoadedBinaryInfo info{};
#ifdef __ANDROID__
    struct CallbackCtx {
        LoadedBinaryInfo* out;
    } ctx{&info};

    dl_iterate_phdr(
        [](struct dl_phdr_info* ph, size_t /*size*/, void* data) -> int {
            auto* c = static_cast<CallbackCtx*>(data);
            if (!ph->dlpi_name || std::strstr(ph->dlpi_name, "libminecraftpe.so") == nullptr) {
                return 0;
            }
            c->out->baseAddress = static_cast<uintptr_t>(ph->dlpi_addr);
            for (ElfW(Half) i = 0; i < ph->dlpi_phnum; ++i) {
                const ElfW(Phdr)& seg = ph->dlpi_phdr[i];
                if (seg.p_type != PT_NOTE) continue;

                const uint8_t* ptr = reinterpret_cast<const uint8_t*>(ph->dlpi_addr + seg.p_vaddr);
                const uint8_t* end = ptr + seg.p_memsz;
                while (static_cast<size_t>(end - ptr) >= sizeof(ElfW(Nhdr))) {
                    ElfW(Nhdr) nhdr{};
                    std::memcpy(&nhdr, ptr, sizeof(nhdr));
                    ptr += sizeof(nhdr);

                    size_t nameAligned = (static_cast<size_t>(nhdr.n_namesz) + 3u) & ~size_t{3u};
                    size_t descAligned = (static_cast<size_t>(nhdr.n_descsz) + 3u) & ~size_t{3u};
                    size_t rem = static_cast<size_t>(end - ptr);
                    if (nameAligned > rem || descAligned > rem - nameAligned) break;

                    if (nhdr.n_type == NT_GNU_BUILD_ID && nhdr.n_namesz == 4 &&
                        std::memcmp(ptr, "GNU\0", 4) == 0) {
                        const uint8_t* desc = ptr + nameAligned;
                        std::string hex;
                        hex.reserve(static_cast<size_t>(nhdr.n_descsz) * 2u);
                        for (uint32_t b = 0; b < nhdr.n_descsz; ++b) {
                            char tmp[3];
                            std::snprintf(tmp, sizeof(tmp), "%02x", desc[b]);
                            hex.append(tmp, 2);
                        }
                        c->out->buildIdHex = std::move(hex);
                        c->out->buildIdMatches = verifyBuildIdHex(c->out->buildIdHex);
                        return 1;
                    }
                    ptr += nameAligned + descAligned;
                }
            }
            return 1;
        },
        &ctx);
#endif
    return info;
}

} // namespace dreams::offsets
