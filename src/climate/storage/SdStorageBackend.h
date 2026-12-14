#pragma once

#include "climate/storage/HistorySessionCatalog.h"
#include "climate/storage/Stage27LogStorageBackend.h"

#include <sdmmc_cmd.h>

#include <cstdint>
#include <cstdio>
#include <dirent.h>

namespace growbox::app::climate_io::storage {

class SdStorageBackend final : public Stage27LogStorageBackend {
public:
  struct Pins {
    int mosi = 40;
    int miso = 13;
    int sclk = 39;
    int cs = 10;
    int power = -1;
  };

  SdStorageBackend(Pins pins, bool use_cmd0_precondition) noexcept
      : pins_(pins), use_cmd0_precondition_(use_cmd0_precondition) {}

  Stage27StorageBackendKind kind() const noexcept override {
    return Stage27StorageBackendKind::Sd;
  }

  bool initialize() noexcept override;
  bool mount() noexcept override;
  bool beginSession(const char* session_header, std::uint32_t session_id) noexcept override;
  bool appendLine(const char* data, std::size_t length) noexcept override;
  void close() noexcept override;
  // Called exclusively by the existing storage worker.
  LogPageResult readSessionPage(char* buffer, std::size_t capacity, long end,
                                std::uint32_t session) noexcept;
  HistoryReadResult readSessionCatalog(char* buffer, std::size_t capacity,
                                       const HistoryCursor& cursor) noexcept;

private:
  bool enablePower() noexcept;
  void disablePower() noexcept;
  void releaseSpiBus() noexcept;
  void closeFile() noexcept;
  void closeCatalog() noexcept;

  Pins pins_{};
  bool use_cmd0_precondition_ = false;
  bool power_configured_ = false;
  bool spi_initialized_ = false;
  sdmmc_card_t* card_ = nullptr;
  std::FILE* file_ = nullptr;
  DIR* catalog_dir_ = nullptr;
  HistoryCursor catalog_cursor_{};
  HistorySessionCatalog catalog_{};
};

} // namespace growbox::app::climate_io::storage
