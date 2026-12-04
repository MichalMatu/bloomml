#pragma once

#include "climate/runtime/admin/LocalSessionOwner.h"

namespace growbox::app::climate_io::runtime::admin {

inline constexpr std::string_view kSessionCookieName = "__Host-bloomml";
inline constexpr std::string_view kCookieAttributes = "; Path=/; Secure; HttpOnly; SameSite=Strict";
inline constexpr std::size_t kCookieHeaderBytes = 160U;

// A bounded single session cookie. Other cookies are ignored; duplicate
// session names or malformed token bytes are rejected.
inline bool decodeSessionCookie(std::string_view header, LocalSessionToken& token) noexcept {
  token.fill(0U);
  bool found = false;
  while (!header.empty()) {
    const auto separator = header.find(';');
    auto field = header.substr(0U, separator);
    while (!field.empty() && field.front() == ' ')
      field.remove_prefix(1U);
    const auto equal = field.find('=');
    if (field.substr(0U, equal) == kSessionCookieName) {
      if (found || equal == std::string_view::npos)
        return false;
      const auto value = field.substr(equal + 1U);
      if (value.size() != token.size() * 2U)
        return false;
      const auto hex = [](char c) {
        if (c >= '0' && c <= '9')
          return c - '0';
        if (c >= 'a' && c <= 'f')
          return c - 'a' + 10;
        return -1;
      };
      for (std::size_t i = 0U; i < token.size(); ++i) {
        const int hi = hex(value[2U * i]);
        const int lo = hex(value[2U * i + 1U]);
        if (hi < 0 || lo < 0)
          return false;
        token[i] = static_cast<std::uint8_t>(hi * 16 + lo);
      }
      found = true;
    }
    if (separator == std::string_view::npos)
      break;
    header.remove_prefix(separator + 1U);
  }
  return found;
}

inline std::array<char, kCookieHeaderBytes> encodeSessionCookie(
    const LocalSessionToken& token) noexcept {
  std::array<char, kCookieHeaderBytes> out{};
  std::size_t at = 0U;
  for (const char c : kSessionCookieName)
    out[at++] = c;
  out[at++] = '=';
  constexpr char digits[] = "0123456789abcdef";
  for (const auto byte : token) {
    out[at++] = digits[byte >> 4U];
    out[at++] = digits[byte & 15U];
  }
  for (const char c : kCookieAttributes)
    out[at++] = c;
  return out;
}

inline constexpr char kExpiredSessionCookie[] =
    "__Host-bloomml=; Path=/; Secure; HttpOnly; SameSite=Strict; Max-Age=0";

} // namespace growbox::app::climate_io::runtime::admin
