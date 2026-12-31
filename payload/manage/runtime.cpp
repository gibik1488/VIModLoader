#include "online.h"
#include "unzip.h"
#include <sys/stat.h>
#include <unistd.h>
#include <cstring>
extern "C" const unsigned char catalog_files_begin[], catalog_files_end[];

namespace manage::online {
// Never replace a user's copy. Check every parent rather than following a link.
Why resources(const std::string& root, bool lua_only) {
    if (!is_real_folder(root)) return "write";
    auto p = catalog_files_begin;
    while (p < catalog_files_end) {
        if (catalog_files_end - p < 6) return "broken";
        uint16_t n;
        uint32_t size;
        memcpy(&n, p, 2);
        memcpy(&size, p + 2, 4);
        p += 6;
        if (uint64_t(catalog_files_end - p) < uint64_t(n) + size) return "broken";
        std::string name(reinterpret_cast<const char*>(p), n), safe;
        if (!clean_name(name, &safe) || safe != name) return "unsafe";
        const bool lua = name == "ViceLua.asi";
        if (!lua && name != "VISE/plugins/vise-luau.asi" && name.find("VISE/scripts/lib/") != 0) return "unsafe";
        p += n;
        if (lua == lua_only) {
            for (size_t i = name.find('/'); i != std::string::npos; i = name.find('/', i + 1)) {
                const auto parent = join(root, name.substr(0, i));
                if (!is_real_folder(parent) && (mkdir(parent.c_str(), 0755) || !is_real_folder(parent))) return "write";
            }
            const auto file = join(root, name);
            struct stat st;
            if (!lstat(file.c_str(), &st)) {
                if (!S_ISREG(st.st_mode)) return "unsafe";
            } else {
                Output out;
                if (Why w = out.open(file)) return w;
                Why w = out.write(p, size);
                if (out.close() && !w) w = "write";
                if (w) { unlink(file.c_str()); return w; }
            }
        }
        p += size;
    }
    return nullptr;
}
}
