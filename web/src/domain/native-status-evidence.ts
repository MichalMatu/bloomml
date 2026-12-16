import type { NativeStatusEvidence } from "./native-status-view"
import { goalFlags } from "./native-status-view"

// Validate the projection's wire subset, not the historical commissioning
// envelope. No transport, polling, clock or output authority is owned here.
type RecordValue = Record<string, unknown>

function requireValid(condition: unknown): asserts condition {
  if (!condition) throw new Error("Invalid controller status evidence")
}

function record(value: unknown): RecordValue {
  requireValid(
    value !== null && typeof value === "object" && !Array.isArray(value)
  )
  return value as RecordValue
}

function oneOf(value: unknown, ...allowed: string[]): boolean {
  return typeof value === "string" && allowed.includes(value)
}

function uint(value: unknown, max = Number.MAX_SAFE_INTEGER): boolean {
  return (
    typeof value === "number" &&
    Number.isSafeInteger(value) &&
    value >= 0 &&
    value <= max
  )
}

function level(value: unknown): boolean {
  return (
    typeof value === "number" &&
    Number.isFinite(value) &&
    value >= 0 &&
    value <= 1
  )
}

function state(value: unknown): boolean {
  return oneOf(value, "off", "on")
}

function source(value: unknown): boolean {
  return oneOf(
    value,
    "climate",
    "schedule",
    "manual",
    "safety",
    "lifecycle",
    "maintenance"
  )
}

function measurement(value: unknown): void {
  const m = record(value)
  if (m.status === "unavailable") {
    requireValid(m.value === null && m.age_ms === null)
  } else if (m.status === "invalid") {
    requireValid(m.value === null && uint(m.age_ms))
  } else {
    requireValid(
      oneOf(m.status, "fresh", "stale") &&
        uint(m.age_ms) &&
        typeof m.value === "number" &&
        Number.isFinite(m.value)
    )
  }
}

function policyLevels(value: unknown): void {
  // Partial diagnostic proposals are supported by the presentation subset.
  if (value === undefined || value === null) return
  const levels = record(value)
  for (const role of [
    "heater",
    "cooler",
    "exhaust_fan",
    "humidifier",
    "dehumidifier",
    "co2_doser",
  ]) {
    if (role in levels)
      requireValid(levels[role] === null || level(levels[role]))
  }
}

function validateOptionalInput(input: RecordValue): void {
  if (input.humidity_mode !== undefined)
    requireValid(oneOf(input.humidity_mode, "rh", "vpd"))
  if (input.targets !== undefined) {
    const t = record(input.targets)
    for (const key of [
      "air_temperature_c",
      "relative_humidity_pct",
      "air_vpd_kpa",
      "co2_ppm",
    ])
      requireValid(typeof t[key] === "number" && Number.isFinite(t[key]))
    requireValid(typeof t.co2_enabled === "boolean")
    for (const key of ["temperature_enabled", "humidity_enabled"])
      if (key in t) requireValid(typeof t[key] === "boolean")
  }
  if (input.capabilities !== undefined) {
    const c = record(input.capabilities)
    for (const key of [
      "heater",
      "cooler",
      "exhaust_fan",
      "humidifier",
      "dehumidifier",
      "co2_doser",
    ])
      requireValid(typeof c[key] === "boolean")
  }
}
function validateGoals(value: unknown): void {
  if (value === undefined || value === null) return
  const goals = record(value)
  for (const [key] of goalFlags) {
    // Older diagnostics omitted ventilation_uncertain; accept only this known legacy omission.
    if (key === "ventilation_uncertain" && !(key in goals)) continue
    requireValid(uint(goals[key], 7))
  }
}

function validateCycle(value: unknown): void {
  const cycle = record(value)
  requireValid(
    oneOf(
      cycle.io_status,
      "ok",
      "input_unavailable",
      "actuator_apply_failed",
      "actuator_fault_latched",
      "partial_execution"
    )
  )
  if (cycle.input !== null) {
    const input = record(cycle.input)
    const values = record(input.measurements)
    for (const name of [
      "air_temperature_c",
      "relative_humidity_pct",
      "co2_ppm",
    ])
      measurement(values[name])
    for (const name of ["outside_temperature_c", "outside_humidity_pct"])
      if (name in values) measurement(values[name])
    validateOptionalInput(input)
  }
  if (cycle.decision !== null) {
    const decision = record(cycle.decision)
    requireValid(
      oneOf(decision.mode, "rule", "ml_shadow", "ml_active") &&
        typeof decision.authoritative_ml === "boolean" &&
        oneOf(
          decision.runtime_status,
          "ok",
          "ml_provider_missing",
          "ml_inference_failed",
          "ml_active_not_allowed",
          "ml_unsupported_goals"
        )
    )
    requireValid(
      !decision.authoritative_ml ||
        (decision.mode === "ml_active" && decision.ml_safe != null)
    )
    policyLevels(decision.rule_safe)
    policyLevels(decision.ml_safe)
    validateGoals(decision.rule_goals)
    validateGoals(decision.ml_goals)
    for (const key of ["safety_interventions", "arbitration_interventions"])
      if (key in decision) requireValid(uint(decision[key], 16383))
  }
}

function validateOutputs(value: unknown): void {
  if (value === null) return
  const endpoints = record(value).endpoints
  requireValid(Array.isArray(endpoints) && endpoints.length <= 7)
  const ids = new Set<number>()
  const rfSlots = new Set<number>()
  for (const raw of endpoints) {
    const e = record(raw)
    const id = e.endpoint_id
    requireValid(typeof id === "number" && uint(id, 65534) && !ids.has(id))
    ids.add(id)
    if ("rf_binding" in e) {
      const b = record(e.rf_binding)
      requireValid(typeof b.slot === "number" && uint(b.slot, 3) && b.slot >= 1 &&
        !rfSlots.has(b.slot) &&
        oneOf(b.role, "exhaust_fan", "light", "humidifier", "heater", "cooler", "dehumidifier", "co2_doser") &&
        uint(b.min_on_ms, 3600000) && uint(b.min_off_ms, 3600000))
      rfSlots.add(b.slot)
    }
    if ("owner_mode" in e) {
      const mode = record(e.owner_mode)
      requireValid(
        oneOf(mode.mode, "locked", "auto", "manual") &&
          (mode.mode === "manual"
            ? state(mode.manual_requested)
            : mode.manual_requested === null)
      )
    }
    requireValid(e.resolved === null || state(e.resolved))
    if (e.requested !== null) {
      const r = record(e.requested)
      requireValid(level(r.level) && source(r.source))
    }
    if (e.attempt !== null) {
      const a = record(e.attempt)
      requireValid(
        state(record(a.command).state) &&
          oneOf(a.status, "not_attempted", "completed", "failed") &&
          oneOf(
            a.error,
            "none",
            "invalid_endpoint",
            "invalid_command",
            "unavailable",
            "busy",
            "io_failure"
          )
      )
    }
    if (e.last_successful_command !== null) {
      const last = record(e.last_successful_command)
      requireValid(
        state(last.state) && oneOf(last.provenance, "current_boot", "restored")
      )
    }
    if (e.physical_observation !== null) {
      const physical = record(e.physical_observation)
      requireValid(
        state(physical.state) && typeof physical.independent === "boolean"
      )
    }
  }
}

function validateHealth(value: unknown): void {
  const health = record(value)
  requireValid(
    oneOf(record(health.wifi).state, "unknown", "disconnected", "ip_ready")
  )
  if (health.storage !== null) {
    const storage = record(health.storage)
    requireValid(
      oneOf(storage.backend, "none", "sd", "flash") &&
        typeof storage.sd_mounted === "boolean" &&
        uint(storage.write_errors, 4294967295) &&
        uint(storage.queue_drops, 4294967295)
    )
    if ("captured_ms" in storage) requireValid(uint(storage.captured_ms))
    if ("last_write_ms" in storage)
      requireValid(
        storage.last_write_ms === null ||
          (uint(storage.last_write_ms) &&
            uint(storage.captured_ms) &&
            Number(storage.last_write_ms) <= Number(storage.captured_ms))
      )
  }
  if (health.profile !== null) {
    const profile = record(health.profile)
    requireValid(
      oneOf(profile.active_origin, "unknown", "builtin_mint", "neutral_ram") &&
        (profile.active_generation === null ||
          uint(profile.active_generation, 4294967295)) &&
        (profile.stored_generation === null ||
          uint(profile.stored_generation, 4294967295))
    )
  }
}

function validateClock(value: unknown): void {
  if (value === undefined) return
  const clock = record(value)
  requireValid(typeof clock.valid === "boolean")
  requireValid(
    clock.valid
      ? uint(clock.unix_time_s, 7258118399) &&
          Number(clock.unix_time_s) >= 946684800
      : clock.unix_time_s === null
  )
  requireValid(
    clock.last_ntp_sync_unix_s === null ||
      (uint(clock.last_ntp_sync_unix_s, 4102444799) &&
        Number(clock.last_ntp_sync_unix_s) >= 1577836800)
  )
}

export function assertNativeStatusEvidence(
  value: unknown
): asserts value is NativeStatusEvidence {
  const root = record(value)
  validateCycle(root.cycle)
  const supervisor = record(root.supervisor)
  requireValid(
    oneOf(
      supervisor.mode,
      "boot_locked",
      "arming",
      "automatic",
      "recovering",
      "disabled",
      "fault_locked",
      "maintenance_locked"
    ) && typeof supervisor.output_ready === "boolean"
  )
  validateOutputs(root.outputs)
  validateHealth(root.health)
  validateClock(root.local_clock)
}
