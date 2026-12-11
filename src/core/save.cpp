// PocketGames. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include <cstring>
#include "save.h"
#include <cstdio>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <zlib.h>

namespace pg {

static std::string g_dir = ".";

uint32_t crc32of(const uint8_t* p, size_t n) { return uint32_t(crc32(0, p, uInt(n))); }
void setSaveDir(const std::string& dir) { g_dir = dir; }
const std::string& saveDir() { return g_dir; }

static std::string full(const std::string& name) { return g_dir + "/" + name; }

static void mkdirs(const std::string& path) {
    for (size_t i = 1; i < path.size(); ++i)
        if (path[i] == '/') { std::string d = path.substr(0, i); mkdir(d.c_str(), 0755); }
}

static bool writeAll(const std::string& path, const std::vector<uint8_t>& d) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(d.data(), 1, d.size(), f) == d.size();
    ok = (fflush(f) == 0) && ok;
    ok = (fsync(fileno(f)) == 0) && ok; // reach the disk before the rename, or a power loss can leave an empty file
    fclose(f);
    return ok;
}

static bool readAll(const std::string& path, std::vector<uint8_t>& d) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    d.clear();
    uint8_t tmp[4096]; size_t n;
    while ((n = fread(tmp, 1, sizeof tmp, f)) > 0) d.insert(d.end(), tmp, tmp + n);
    fclose(f);
    return true;
}

static bool decode(const std::vector<uint8_t>& d, std::vector<uint8_t>& payload, uint16_t* schema) {
    if (d.size() < 14 || std::memcmp(d.data(), "PGSV", 4) != 0) return false;
    Reader r(d.data() + 4, d.size() - 4);
    uint16_t sc = r.u16();
    uint32_t len = r.u32();
    if (size_t(len) + 14 != d.size()) return false;
    const uint8_t* p = d.data() + 10;
    uint32_t crc; std::memcpy(&crc, p + len, 4);
    if (crc != crc32of(p, len)) return false;
    payload.assign(p, p + len);
    if (schema) *schema = sc;
    return true;
}

bool saveFile(const std::string& name, uint16_t schema, const std::vector<uint8_t>& payload) {
    std::string path = full(name);
    mkdirs(path);
    std::vector<uint8_t> d = {'P', 'G', 'S', 'V'};
    Writer w; w.u16(schema); w.u32(uint32_t(payload.size()));
    d.insert(d.end(), w.buf.begin(), w.buf.end());
    d.insert(d.end(), payload.begin(), payload.end());
    uint32_t crc = crc32of(payload.data(), payload.size());
    uint8_t c4[4]; std::memcpy(c4, &crc, 4);
    d.insert(d.end(), c4, c4 + 4);
    if (!writeAll(path + ".tmp", d)) return false;
    // keep the previous version as .bak — but only if it is valid, never replace a good .bak with junk
    std::vector<uint8_t> old, oldPayload;
    if (readAll(path, old) && decode(old, oldPayload, nullptr)) std::rename(path.c_str(), (path + ".bak").c_str());
    bool ok = std::rename((path + ".tmp").c_str(), path.c_str()) == 0;
    std::string dir = path.substr(0, path.find_last_of('/'));
    int fd = open(dir.c_str(), O_RDONLY);
    if (fd >= 0) { fsync(fd); close(fd); }               // persist the renames themselves
    return ok;
}

bool loadFile(const std::string& name, std::vector<uint8_t>& payload, uint16_t* schemaOut) {
    std::vector<uint8_t> d;
    std::string path = full(name);
    if (readAll(path, d) && decode(d, payload, schemaOut)) return true;
    if (readAll(path + ".bak", d) && decode(d, payload, schemaOut)) return true;
    return false;
}

void removeFile(const std::string& name) {
    std::string p = full(name);
    std::remove(p.c_str()); std::remove((p + ".bak").c_str());
}

} // namespace pg
