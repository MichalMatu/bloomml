#pragma once

#include "climate/runtime/admin/LocalPasswordVerifier.h"
#include "climate/runtime/admin/LocalSessionOwner.h"

namespace growbox::app::climate_io::runtime::admin {

// The commissioning owner supplies an immutable enrolled record and a
// qualified secure entropy source. Both must remain valid for this lifetime.
// No entropy fallback, credential persistence, or network listener.
class LocalSessionCrypto final {
public:
  using EntropySource = bool (*)(LocalSessionToken&) noexcept;

  LocalSessionCrypto(const LocalPasswordRecord& record, EntropySource entropy) noexcept
      : record_(record), entropy_(entropy) {}
  LocalSessionCrypto(const LocalSessionCrypto&) = delete;
  LocalSessionCrypto& operator=(const LocalSessionCrypto&) = delete;

  bool verify(std::string_view password) const noexcept;
  bool generate(LocalSessionToken& token) const noexcept;
  bool equal(const LocalSessionToken& a, const LocalSessionToken& b) const noexcept;
  void clear(LocalSessionToken& token) const noexcept;
  bool verifyProof(const LocalSessionToken& key, std::string_view canonical,
                   const LocalSessionToken& tag) const noexcept;

private:
  const LocalPasswordRecord& record_;
  const EntropySource entropy_;
};

} // namespace growbox::app::climate_io::runtime::admin
