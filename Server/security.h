#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace Validation {
    constexpr std::array<bool, 256> make_table(std::string_view extra, bool allow_digits, bool allow_utf8) {
        std::array<bool, 256> t{};

        for (int c = 'a'; c <= 'z'; ++c) t[c] = true;
        for (int c = 'A'; c <= 'Z'; ++c) t[c] = true;
        if (allow_digits) for (int c = '0'; c <= '9'; ++c) t[c] = true;
        for (unsigned char c : extra) t[c] = true;
        if (allow_utf8) for (int c = 0x80; c <= 0xFF; ++c) t[c] = true;
        
        return t;
    }

    static constexpr auto USERNAME_TABLE = make_table("._-", true, false);
    static constexpr auto NAME_TABLE     = make_table(" ._-'()", true, true);
    static constexpr auto FILENAME_TABLE = make_table(" ._-()[]+!@#$%^&*|", true, true);
    static constexpr auto HEX_TABLE      = make_table("0123456789abcdefABCDEF", false, false);

    inline bool matches_table(std::string_view sv, const std::array<bool, 256>& table) {
        for (unsigned char c : sv) if (!table[c]) return false;
        
        return true;
    }

    // Conversie strictă în întreg fără semne suplimentare sau caractere reziduale
    inline bool parse_positive_u64(std::string_view sv, uint64_t& out) {
        if (sv.empty() || sv.size() > 20) return false;
        uint64_t val = 0;
        auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), val);
        if (ec != std::errc() || ptr != sv.data() + sv.size() || val == 0) return false;
        out = val;
        return true;
    }

    inline bool parse_non_negative_u64(std::string_view sv, uint64_t& out) {
        if (sv.empty() || sv.size() > 20) return false;
        uint64_t val = 0;
        auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), val);
        if (ec != std::errc() || ptr != sv.data() + sv.size()) return false;
        out = val;
        return true;
    }

    inline bool is_bool_flag(std::string_view sv) {
        return sv == "0" || sv == "1";
    }

    inline bool is_valid_username(std::string_view sv) {
        if (sv.size() < 3 || sv.size() > 32) return false;
        if (sv.front() == '.' || sv.front() == '-' || sv.back() == '.' || sv.back() == '-') return false;
        if (sv.find("..") != std::string_view::npos) return false;
        return matches_table(sv, USERNAME_TABLE);
    }

    inline bool is_valid_password(std::string_view sv) {
        if (sv.size() < 8 || sv.size() > 64) return false;
        for (unsigned char c : sv) if (c < 0x20 || c == 0x7F) return false;
        
        return true;
    }

    inline bool is_valid_display_name(std::string_view sv, size_t max_len = 64) {
        // max_len e în caractere, nu octeți:
        if (sv.empty() || sv.size() > max_len * 4) return false;
        size_t chars = std::count_if(sv.begin(), sv.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; });
        if (chars == 0 || chars > max_len) return false;
        if (sv.front() == ' ' || sv.back() == ' ') return false;
        return matches_table(sv, NAME_TABLE);
    }

    // Text liber (mesaje, descrieri, căutări): permite '\n', '\r', '\t', respinge '\0' și șiruri doar din spații
    inline bool is_valid_text(std::string_view sv, size_t max_len) {
        if (sv.empty() || sv.size() > max_len) return false;
        bool has_visible = false;
        for (unsigned char c : sv) {
            if (c == 0x7F) return false;
            if (c < 0x20 && c != '\n' && c != '\r' && c != '\t') return false;
            if (c > 0x20) has_visible = true;
        }
        return has_visible;
    }

    inline bool is_valid_filename(std::string_view sv) {
        if (sv.empty() || sv.size() > 128) return false;
        if (sv == "." || sv == ".." || sv.find("..") != std::string_view::npos) return false;
        if (sv.front() == ' ' || sv.back() == ' ' || sv.back() == '.') return false;
        return matches_table(sv, FILENAME_TABLE);
    }

    // Verifică dimensiunea (max 10 MiB) și semnătura binară (JPEG, PNG, WebP)
    inline bool is_valid_image_blob(std::string_view blob) {
        static constexpr size_t MAX_IMG_BYTES = 10 * 1024 * 1024;
        if (blob.size() < 12 || blob.size() > MAX_IMG_BYTES) return false;

        const auto* b = reinterpret_cast<const unsigned char*>(blob.data());

        // JPEG: FF D8 FF
        if (b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF) return true;
        // PNG: 89 50 4E 47 0D 0A 1A 0A
        if (b[0] == 0x89 && b[1] == 0x50 && b[2] == 0x4E && b[3] == 0x47 &&
            b[4] == 0x0D && b[5] == 0x0A && b[6] == 0x1A && b[7] == 0x0A) return true;
        // WebP: "RIFF" + 4B size + "WEBP"
        if (memcmp(b, "RIFF", 4) == 0 && memcmp(b + 8, "WEBP", 4) == 0) return true;

        return false;
    }

}