#include "climate/runtime/console/Stage28ServiceConsoleSystemCommands.h"

#include "climate/display/CrowPanelDisplayService.h"
#include "climate/input/ble/BleClimateScanner.h"
#include "climate/runtime/network/RuntimeWifiProvisioningTask.h"
#ifdef BLOOMML_LOCAL_HTTP
#include "climate/runtime/admin/EspLocalHttpPanel.h"
#endif
#include "climate/input/rtc/Ds3231ClockSource.h"
#include "climate/input/sensors/Scd41InsideSource.h"
#include "climate/rf433/Rf433HardwareConfig.h"
#include "climate/runtime/RuntimeAdapters.h"
#include "climate/runtime/diagnostics/RfDiagnostics.h"
#include "climate/runtime/diagnostics/Stage28ePlatformDiagnostics.h"
#include "climate/runtime/profile/IpoProfileActivationTransaction.h"
#include "climate/runtime/profile/IpoProfileDiagnosticNames.h"
#include "climate/runtime/profile/IpoProfileNvsJournal.h"
#include "climate/runtime/profile/IpoProfileReadback.h"
#include "climate/runtime/schedule/EuropeWarsawTime.h"
#include "climate/runtime/schedule/RuntimeScheduleProfile.h"
#include "climate/storage/Stage27TelemetryLogger.h"

#include <array>
#include <cstring>
#include <esp_heap_caps.h>
#include <esp_memory_utils.h>
#include <freertos/FreeRTOS.h>
#include <freertos/idf_additions.h>
#include <freertos/task.h>
#include <sdkconfig.h>
#if defined(BLOOMML_LOCAL_HTTP) && CONFIG_HEAP_TASK_TRACKING
#include <esp_heap_task_info.h>
#endif

namespace growbox::app::climate_io::runtime {
namespace {
std::uint32_t knownConfiguredTaskStackBytes(const char* name) noexcept {
  if (name == nullptr)
    return 0U;
  if (std::strcmp(name, "main") == 0)
    return static_cast<std::uint32_t>(CONFIG_ESP_MAIN_TASK_STACK_SIZE);
  if (std::strcmp(name, "stage27_store") == 0)
    return storage::Stage27TelemetryLogger::taskStackBytes();
  if (std::strcmp(name, "eink_display") == 0)
    return display::CrowPanelDisplayService::taskStackBytes();
  if (std::strcmp(name, "wifi_provision") == 0)
    return RuntimeWifiProvisioningTask::taskStackBytes();
#ifdef BLOOMML_LOCAL_HTTP
  if (std::strcmp(name, "local_http") == 0)
    return admin::EspLocalHttpPanel::taskStackBytes();
  if (std::strcmp(name, "httpd") == 0)
    return admin::EspLocalHttpPanel::serverStackBytes();
#endif
#if defined(CONFIG_ESP_IPC_TASK_STACK_SIZE)
  if (std::strcmp(name, "ipc0") == 0 || std::strcmp(name, "ipc1") == 0)
    return static_cast<std::uint32_t>(CONFIG_ESP_IPC_TASK_STACK_SIZE);
#endif
#if defined(CONFIG_FREERTOS_IDLE_TASK_STACKSIZE)
  if (std::strcmp(name, "IDLE0") == 0 || std::strcmp(name, "IDLE1") == 0)
    return static_cast<std::uint32_t>(CONFIG_FREERTOS_IDLE_TASK_STACKSIZE);
#endif
#if defined(CONFIG_FREERTOS_TIMER_TASK_STACK_DEPTH)
  if (std::strcmp(name, "Tmr Svc") == 0)
    return static_cast<std::uint32_t>(CONFIG_FREERTOS_TIMER_TASK_STACK_DEPTH);
#endif
#if defined(CONFIG_LWIP_TCPIP_TASK_STACK_SIZE)
  if (std::strcmp(name, "tiT") == 0)
    return static_cast<std::uint32_t>(CONFIG_LWIP_TCPIP_TASK_STACK_SIZE);
#endif
#if defined(CONFIG_ESP_TIMER_TASK_STACK_SIZE)
  if (std::strcmp(name, "esp_timer") == 0)
    return static_cast<std::uint32_t>(CONFIG_ESP_TIMER_TASK_STACK_SIZE);
#endif
#if defined(CONFIG_ESP_SYSTEM_EVENT_TASK_STACK_SIZE)
  if (std::strcmp(name, "sys_evt") == 0)
    return static_cast<std::uint32_t>(CONFIG_ESP_SYSTEM_EVENT_TASK_STACK_SIZE);
#endif
#if defined(CONFIG_BT_NIMBLE_HOST_TASK_STACK_SIZE)
  if (std::strcmp(name, "nimble_host") == 0)
    return static_cast<std::uint32_t>(CONFIG_BT_NIMBLE_HOST_TASK_STACK_SIZE);
#endif
  return 0U;
}

const char* stackMarginSeverityName(StackMarginSeverity severity) noexcept {
  switch (severity) {
  case StackMarginSeverity::Normal:
    return "normal";
  case StackMarginSeverity::Warning:
    return "warning";
  case StackMarginSeverity::Critical:
    return "critical";
  case StackMarginSeverity::Unknown:
    break;
  }
  return "unknown";
}
} // namespace

void Stage28ServiceConsoleSystemCommands::printStatus(std::uint64_t now_ms) noexcept {
  const auto& boot = bootIdentity(config_.firmware_sha);
  const RuntimeMemoryMetrics memory = sampleRuntimeMemoryMetrics();
  const UBaseType_t stack_watermark_bytes = uxTaskGetStackHighWaterMark(nullptr);

  UBaseType_t task_total = 0U;
  UBaseType_t task_captured = 0U;
  TaskStatus_t* task_status = nullptr;
#if CONFIG_FREERTOS_USE_TRACE_FACILITY
  task_total = uxTaskGetNumberOfTasks();
  const UBaseType_t task_capacity = task_total + 2U;
  const std::size_t task_bytes = static_cast<std::size_t>(task_capacity) * sizeof(TaskStatus_t);
  task_status =
      static_cast<TaskStatus_t*>(heap_caps_malloc(task_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (task_status != nullptr) {
    task_captured = uxTaskGetSystemState(task_status, task_capacity, nullptr);
  }
#endif

  sink_.writeFormatted(
      "status firmware_sha=%s boot_id=%08lx reset_reason=%ld uptime_ms=%llu outputs=%s rf_ready=%d "
      "internal_total=%lu internal_free=%lu internal_min=%lu internal_largest=%lu "
      "psram_total=%lu psram_free=%lu psram_min=%lu psram_largest=%lu "
      "free_internal=%lu free_psram=%lu stack_high_water=%lu current_task_stack_hwm_bytes=%lu "
      "task_total=%lu task_captured=%lu task_snapshot_psram=%d "
      "hwm_semantics=min_free_since_create\r\n",
      boot.firmware_sha, static_cast<unsigned long>(boot.boot_id),
      static_cast<long>(boot.reset_reason), static_cast<unsigned long long>(now_ms),
      outputModeName(), rf_diagnostics_.ready(),
      static_cast<unsigned long>(memory.internal.total_bytes),
      static_cast<unsigned long>(memory.internal.free_bytes),
      static_cast<unsigned long>(memory.internal.minimum_free_bytes),
      static_cast<unsigned long>(memory.internal.largest_free_block_bytes),
      static_cast<unsigned long>(memory.psram.total_bytes),
      static_cast<unsigned long>(memory.psram.free_bytes),
      static_cast<unsigned long>(memory.psram.minimum_free_bytes),
      static_cast<unsigned long>(memory.psram.largest_free_block_bytes),
      static_cast<unsigned long>(memory.internal.free_bytes),
      static_cast<unsigned long>(memory.psram.free_bytes),
      static_cast<unsigned long>(stack_watermark_bytes),
      static_cast<unsigned long>(stack_watermark_bytes), static_cast<unsigned long>(task_total),
      static_cast<unsigned long>(task_captured), task_status != nullptr);

  status_contributor_.printStatusDetails();
  // Concise machine-readable status names; numeric legacy lines remain
  // unchanged for existing diagnostics parsers. Unknown sensor age must not
  // be mistaken for a confirmed fresh reading.
  const auto inside_health = config_.inside_source != nullptr
                                 ? config_.inside_source->lastSelections()
                                 : std::array<::growbox::ipo::SignalSelection, 3U>{};
  const auto outside_health = config_.nearby_source != nullptr
                                  ? config_.nearby_source->lastSelections()
                                  : std::array<::growbox::ipo::SignalSelection, 2U>{};
  const auto active_truth =
      config_.profile_activation != nullptr ? config_.profile_activation->readback()
      : config_.schedule_profile != nullptr && config_.profile_store != nullptr
          ? profile::buildIpoProfileReadback(*config_.schedule_profile, *config_.profile_store)
          : profile::IpoProfileReadback{};
  const char* active_kind = active_truth.active_is_operator_v2    ? "operator_v2"
                            : active_truth.active_is_builtin_mint ? "builtin_mint"
                                                                  : "unqualified_ram";
  sink_.writeFormatted("ipo_health inside_t=%s inside_rh=%s inside_co2=%s "
                       "outside_t=%s outside_rh=%s store=%s active=%s applied_v2=%d\r\n",
                       profile::signalSelectionStatusName(inside_health[0].status),
                       profile::signalSelectionStatusName(inside_health[1].status),
                       profile::signalSelectionStatusName(inside_health[2].status),
                       profile::signalSelectionStatusName(outside_health[0].status),
                       profile::signalSelectionStatusName(outside_health[1].status),
                       config_.profile_store != nullptr
                           ? profile::journalStatusName(config_.profile_store->status)
                           : "not_inspected",
                       active_kind, active_truth.active_is_operator_v2);

  // Source selection comes from the previous completed control sample. No
  // fabricated readings or implicit confirmation of a physical RF output.
  if (config_.inside_source != nullptr) {
    const auto& selected = config_.inside_source->lastSelections();
    sink_.writeFormatted(
        "ipo_input inside_t_valid=%d inside_t_device=%u inside_t_fallback=%d inside_t_age_ms=%llu "
        "inside_rh_valid=%d inside_rh_device=%u inside_rh_fallback=%d inside_rh_age_ms=%llu "
        "co2_valid=%d co2_device=%u co2_age_ms=%llu\r\n",
        selected[0].usable(), static_cast<unsigned>(selected[0].device_id),
        selected[0].usable() && selected[0].fallback,
        static_cast<unsigned long long>(selected[0].usable() ? selected[0].age_ms : 0U),
        selected[1].usable(), static_cast<unsigned>(selected[1].device_id),
        selected[1].usable() && selected[1].fallback,
        static_cast<unsigned long long>(selected[1].usable() ? selected[1].age_ms : 0U),
        selected[2].usable(), static_cast<unsigned>(selected[2].device_id),
        static_cast<unsigned long long>(selected[2].usable() ? selected[2].age_ms : 0U));
  }
  if (config_.nearby_source != nullptr) {
    const auto& selected = config_.nearby_source->lastSelections();
    sink_.writeFormatted(
        "ipo_input outside_t_valid=%d outside_t_device=%u outside_t_age_ms=%llu "
        "outside_rh_valid=%d outside_rh_device=%u outside_rh_age_ms=%llu\r\n",
        selected[0].usable(), static_cast<unsigned>(selected[0].device_id),
        static_cast<unsigned long long>(selected[0].usable() ? selected[0].age_ms : 0U),
        selected[1].usable(), static_cast<unsigned>(selected[1].device_id),
        static_cast<unsigned long long>(selected[1].usable() ? selected[1].age_ms : 0U));
  }

  // Read-only profile journal state at boot. It is NEVER an active profile
  // acknowledgement and does not trigger any NVS writes or output commands.
  if (config_.schedule_profile != nullptr && config_.profile_store != nullptr) {
    const auto& truth = active_truth;
    sink_.writeFormatted("ipo_readback active_kind=%s active_ram_generation=%lu "
                         "active_schedule_hash=%08lx stored_generation=%lu "
                         "stored_record_crc32=%08lx stored_crc_valid=%d backup=%d "
                         "store_status=%s operator_v2_applied=%d can_apply=0 stored_kind=%s\r\n",
                         active_kind, static_cast<unsigned long>(truth.active_ram_generation),
                         static_cast<unsigned long>(truth.active_schedule_hash),
                         static_cast<unsigned long>(truth.stored_generation),
                         static_cast<unsigned long>(truth.stored_record_fingerprint),
                         truth.stored_fingerprint_valid, truth.stored_is_backup,
                         profile::journalStatusName(truth.journal_status),
                         truth.active_is_operator_v2,
                         !truth.stored_record_valid      ? "none"
                         : truth.stored_is_neutral_draft ? "neutral_draft"
                                                         : "legacy_execution");
  }
  if (config_.profile_store != nullptr) {
    const auto& store = *config_.profile_store;
    sink_.writeFormatted("ipo_store status=%u stored=%d backup=%d stored_generation=%lu "
                         "runtime_source=%s profile_v2_applied=%d\r\n",
                         static_cast<unsigned>(store.status), store.stored, store.selected_backup,
                         static_cast<unsigned long>(store.stored ? store.profile.generation : 0U),
                         active_kind, active_truth.active_is_operator_v2);
  }

  // Read-only active target/schedule evidence. This is an in-RAM profile
  // snapshot, not confirmation of a deployed v2 graph or NVS write.
  if (config_.schedule_profile != nullptr) {
    const auto& owner = *config_.schedule_profile;
    const auto& profile = owner.active();
    sink_.writeFormatted(
        "ipo_profile source=%s generation=%lu schedule_hash=%08lx valid=%d "
        "persisted=%d profile_v2_applied=%d mode=%s day_hour=%u night_hour=%u "
        "day_t=%.2f day_rh=%.2f day_vpd=%.2f "
        "night_t=%.2f night_rh=%.2f night_vpd=%.2f "
        "exhaust=%d humidifier=%d\r\n",
        active_kind, static_cast<unsigned long>(owner.generation()),
        static_cast<unsigned long>(runtimeScheduleFingerprint(profile)), owner.valid(),
        active_truth.active_is_operator_v2 && active_truth.stored_record_valid,
        active_truth.active_is_operator_v2,
        profile.humidity_mode == ::growbox::climate::HumidityControlMode::Vpd ? "VPD" : "RH",
        static_cast<unsigned>(profile.day_start_hour),
        static_cast<unsigned>(profile.night_start_hour),
        static_cast<double>(profile.day.temperature_c),
        static_cast<double>(profile.day.relative_humidity_pct),
        static_cast<double>(profile.day.air_vpd_kpa),
        static_cast<double>(profile.night.temperature_c),
        static_cast<double>(profile.night.relative_humidity_pct),
        static_cast<double>(profile.night.air_vpd_kpa), profile.exhaust_fan_available,
        profile.humidifier_available);
  }

  if (config_.profile_activation != nullptr) {
    sink_.writeFormatted("ipo_activation result=%u failure=%u active=%s store_valid=%d "
                         "active_schedule_hash=%08lx applied_v2=%d gate=hardware_unqualified\r\n",
                         static_cast<unsigned>(config_.profile_activation->lastResult()),
                         static_cast<unsigned>(config_.profile_activation->lastFailure()),
                         active_kind, active_truth.stored_record_valid,
                         static_cast<unsigned long>(active_truth.active_schedule_hash),
                         active_truth.active_is_operator_v2);
  }

  if (config_.timing_metrics != nullptr) {
    const RuntimeTimingMetrics& timing = *config_.timing_metrics;
    sink_.writeFormatted(
        "timing loop_samples=%llu loop_max_us=%llu loop_overruns=%llu loop_budget_us=%llu "
        "control_samples=%llu control_max_us=%llu rf_samples=%llu rf_max_us=%llu "
        "telemetry_samples=%llu telemetry_max_us=%llu console_samples=%llu console_max_us=%llu\r\n",
        static_cast<unsigned long long>(timing.loop_active.sample_count),
        static_cast<unsigned long long>(timing.loop_active.max_us),
        static_cast<unsigned long long>(timing.loop_active.overrun_count),
        static_cast<unsigned long long>(timing.loop_active.budget_us),
        static_cast<unsigned long long>(timing.control_cycle.sample_count),
        static_cast<unsigned long long>(timing.control_cycle.max_us),
        static_cast<unsigned long long>(timing.rf_tick.sample_count),
        static_cast<unsigned long long>(timing.rf_tick.max_us),
        static_cast<unsigned long long>(timing.telemetry.sample_count),
        static_cast<unsigned long long>(timing.telemetry.max_us),
        static_cast<unsigned long long>(timing.service_console.sample_count),
        static_cast<unsigned long long>(timing.service_console.max_us));
  }

  for (UBaseType_t index = 0U; index < task_captured; ++index) {
    const TaskStatus_t& task = task_status[index];
    const std::uint32_t configured_stack_bytes = knownConfiguredTaskStackBytes(task.pcTaskName);
    const std::uint32_t high_water_bytes = static_cast<std::uint32_t>(task.usStackHighWaterMark);
    const StackMarginSeverity severity =
        classifyStackMargin(high_water_bytes, configured_stack_bytes);
    sink_.writeFormatted(
        "task name=%s task_no=%lu core=%ld priority=%lu configured_stack_bytes=%lu "
        "hwm_bytes=%lu worst_hwm_bytes=%lu severity=%s\r\n",
        task.pcTaskName != nullptr ? task.pcTaskName : "unknown",
        static_cast<unsigned long>(task.xTaskNumber),
        static_cast<long>(xTaskGetCoreID(task.xHandle)),
        static_cast<unsigned long>(task.uxCurrentPriority),
        static_cast<unsigned long>(configured_stack_bytes),
        static_cast<unsigned long>(high_water_bytes), static_cast<unsigned long>(high_water_bytes),
        stackMarginSeverityName(severity));
#ifdef BLOOMML_LOCAL_HTTP
    // Classify the address in the captured task snapshot; no dereference
    // of another task's stack, and preserve the existing diagnostic format.
    const char* region = task.pxStackBase == nullptr              ? "unknown"
                         : esp_ptr_external_ram(task.pxStackBase) ? "psram"
                         : esp_ptr_internal(task.pxStackBase)     ? "internal"
                                                                  : "unknown";
    sink_.writeFormatted("task_memory task_no=%lu stack_region=%s\r\n",
                         static_cast<unsigned long>(task.xTaskNumber), region);
#endif
  }
  if (task_status != nullptr) {
    heap_caps_free(task_status);
  }
#if defined(BLOOMML_LOCAL_HTTP) && CONFIG_HEAP_TASK_TRACKING
  // Diagnostic build only. Report allocator-task attribution, not ownership
  // of individual peripherals. Do not emit addresses or allocation contents.
  heap_all_tasks_stat_t stats{};
  const esp_err_t alloc_result = heap_caps_alloc_all_task_stat_arrays(&stats);
  const std::size_t heap_task_capacity = stats.task_count;
  const std::size_t heap_capacity = stats.heap_count;
  const std::size_t block_capacity = stats.alloc_count;
  const esp_err_t collect_result =
      alloc_result == ESP_OK ? heap_caps_get_all_task_stat(&stats) : alloc_result;
  sink_.writeFormatted("heap_tracking alloc_result=%ld collect_result=%ld tasks=%lu\r\n",
                       static_cast<long>(alloc_result), static_cast<long>(collect_result),
                       static_cast<unsigned long>(stats.task_count));
  if (collect_result == ESP_OK && stats.stat_arr != nullptr && stats.task_count <= 64U) {
    for (std::size_t i = 0; i < stats.task_count; ++i) {
      const auto& task = stats.stat_arr[i];
      if (task.heap_count > stats.heap_count ||
          (task.heap_count != 0U && task.heap_stat == nullptr)) {
        sink_.writeText("heap_tracking invalid_snapshot\r\n");
        break;
      }
      std::size_t internal = 0U;
      std::size_t psram = 0U;
      std::size_t other = 0U;
      std::size_t allocations = 0U;
      for (std::size_t j = 0; j < task.heap_count; ++j) {
        const auto& heap = task.heap_stat[j];
        if ((heap.caps & MALLOC_CAP_SPIRAM) != 0U)
          psram += heap.current_usage;
        else if ((heap.caps & MALLOC_CAP_INTERNAL) != 0U)
          internal += heap.current_usage;
        else
          other += heap.current_usage;
        allocations += heap.alloc_count;
      }
      sink_.writeFormatted(
          "heap_task name=%.15s alive=%d current=%lu peak=%lu internal=%lu psram=%lu other=%lu "
          "blocks=%lu\r\n",
          task.name, task.is_alive, static_cast<unsigned long>(task.overall_current_usage),
          static_cast<unsigned long>(task.overall_peak_usage), static_cast<unsigned long>(internal),
          static_cast<unsigned long>(psram), static_cast<unsigned long>(other),
          static_cast<unsigned long>(allocations));
    }
  } else {
    sink_.writeText("heap_tracking snapshot_unavailable\r\n");
  }
  // The SDK sizes and fills arrays in separate locked calls. Concurrent
  // allocations may truncate the result even when ESP_OK is returned.
  // Never claim exhaustive attribution; compare repeated stable snapshots.
  sink_.writeFormatted(
      "heap_tracking_limits task_capacity=%lu heap_capacity=%lu block_capacity=%lu "
      "captured_tasks=%lu captured_heaps=%lu captured_blocks=%lu completeness=unproven\r\n",
      static_cast<unsigned long>(heap_task_capacity), static_cast<unsigned long>(heap_capacity),
      static_cast<unsigned long>(block_capacity), static_cast<unsigned long>(stats.task_count),
      static_cast<unsigned long>(stats.heap_count), static_cast<unsigned long>(stats.alloc_count));
  // Also release partial allocations when the SDK allocation helper fails.
  heap_caps_free_all_task_stat_arrays(&stats);
#endif
}

} // namespace growbox::app::climate_io::runtime
