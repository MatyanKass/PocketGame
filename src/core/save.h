// PocketGames. Copyright (c) 2026 MatyanKass. Apache-2.0.
// Compact binary saves: [magic "PGSV"][u16 schema][u32 len][payload][u32 crc32].
// Writes are atomic: data goes to <file>.tmp, then the old file becomes <file>.bak and .tmp is renamed.
#pragma once
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <string>
#include <vector>

namespace pg {

class Writer {
public:
    std::vector<uint8_t> buf;
    void u8(uint8_t v) { buf.push_back(v); }
    void u16(uint16_t v) { u8(uint8_t(v)); u8(uint8_t(v >> 8)); }
    void u32(uint32_t v) { for (int i = 0; i < 4; ++i) u8(uint8_t(v >> (i * 8))); }
    void i32(int32_t v) { u32(uint32_t(v)); }
    void f32(float v) { uint32_t u; static_assert(sizeof u == sizeof v, ""); std::memcpy(&u, &v, 4); u32(u); }
    void str(const std::string& s) { u32(uint32_t(s.size())); buf.insert(buf.end(), s.begin(), s.end()); }
    void bytes(const uint8_t* p, size_t n) { u32(uint32_t(n)); buf.insert(buf.end(), p, p + n); }
};

class Reader {
public:
    Reader(const uint8_t* p, size_t n) : p_(p), n_(n) {}
    bool ok() const { return ok_; }
    bool atEnd() const { return i_ >= n_; }
    uint8_t u8() { if (i_ >= n_) { ok_ = false; return 0; } return p_[i_++]; }
    uint16_t u16() { uint16_t a = u8(); return uint16_t(a | (u8() << 8)); }
    uint32_t u32() { uint32_t v = 0; for (int i = 0; i < 4; ++i) v |= uint32_t(u8()) << (i * 8); return v; }
    int32_t i32() { return int32_t(u32()); }
    float f32() { uint32_t u = u32(); float f; std::memcpy(&f, &u, 4); return f; }
    std::string str() { uint32_t n = u32(); if (n > n_ - std::min(i_, n_)) { ok_ = false; return {}; } std::string s((const char*)p_ + i_, n); i_ += n; return s; }
    std::vector<uint8_t> bytes() { uint32_t n = u32(); if (n > n_ - std::min(i_, n_)) { ok_ = false; return {}; } std::vector<uint8_t> v(p_ + i_, p_ + i_ + n); i_ += n; return v; }
private:
    const uint8_t* p_; size_t n_; size_t i_ = 0; bool ok_ = true;
};

uint32_t crc32of(const uint8_t* p, size_t n);

// Where all files live (set by the platform layer at startup: internal storage on Android).
void setSaveDir(const std::string& dir);
const std::string& saveDir();

// name like "games/td.sav" (relative to save dir)
bool saveFile(const std::string& name, uint16_t schema, const std::vector<uint8_t>& payload);
// returns false if missing or both main and .bak are corrupt. schemaOut gets the stored schema version.
bool loadFile(const std::string& name, std::vector<uint8_t>& payload, uint16_t* schemaOut = nullptr);
void removeFile(const std::string& name);

} // namespace pg
