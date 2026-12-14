// Presentation subset of native-status.v1.draft.schema.json.
// Input must already be validated by the future wire boundary. This is
// not a decoder, connection state, clock authority or command interface.
type Measurement = {
  status: "unavailable" | "invalid" | "fresh" | "stale"
  value: number | null
  age_ms: number | null
}
type SwitchState = "off" | "on"
type RfBinding = {
  slot: 1 | 2 | 3
  role:
    | "exhaust_fan"
    | "light"
    | "humidifier"
    | "heater"
    | "cooler"
    | "dehumidifier"
    | "co2_doser"
  min_on_ms: number
  min_off_ms: number
}
type Endpoint = {
  rf_binding?: RfBinding
  endpoint_id: number
  owner_mode?: {
    mode: "locked" | "auto" | "manual"
    manual_requested: SwitchState | null
  }
  requested: { level: number; source: string } | null
  resolved: SwitchState | null
  attempt: {
    command: { state: SwitchState }
    status: string
    error: string
  } | null
  last_successful_command: {
    state: SwitchState
    provenance: "current_boot" | "restored"
  } | null
  physical_observation: { state: SwitchState; independent: boolean } | null
}

type PolicyLevels = Partial<
  Record<
    | "heater"
    | "cooler"
    | "exhaust_fan"
    | "humidifier"
    | "dehumidifier"
    | "co2_doser",
    number | null
  >
>

const capabilityLabels = [
  ["heater", "Heating"],
  ["cooler", "Cooling"],
  ["exhaust_fan", "Exhaust"],
  ["humidifier", "Humidification"],
  ["dehumidifier", "Dehumidification"],
  ["co2_doser", "CO₂ dosing"],
] as const
export const goalFlags = [
  ["unmet", "Goal unmet"],
  ["measurement_unusable", "Measurement unusable"],
  ["target_invalid", "Invalid target"],
  ["no_equipment", "No equipment"],
  ["no_usable_route", "No usable route"],
  ["constrained", "Constrained"],
  ["conditional_ventilation", "Conditional ventilation"],
  ["disabled", "Disabled"],
  ["ventilation_uncertain", "Ventilation uncertain"],
] as const
type GoalDiagnostics = Record<(typeof goalFlags)[number][0], number>
type ActiveTargets = {
  air_temperature_c: number
  relative_humidity_pct: number
  air_vpd_kpa: number
  co2_enabled: boolean
  co2_ppm: number
  temperature_enabled?: boolean
  humidity_enabled?: boolean
}
export type NativeStatusEvidence = {
  cycle: {
    input: {
      measurements: {
        air_temperature_c: Measurement
        relative_humidity_pct: Measurement
        co2_ppm: Measurement
        outside_temperature_c?: Measurement
        outside_humidity_pct?: Measurement
      }
      humidity_mode?: "rh" | "vpd"
      targets?: ActiveTargets
      capabilities?: Record<(typeof capabilityLabels)[number][0], boolean>
    } | null
    decision: {
      mode: "rule" | "ml_shadow" | "ml_active"
      authoritative_ml: boolean
      runtime_status: string
      rule_safe?: PolicyLevels | null
      ml_safe?: PolicyLevels | null
      rule_goals?: GoalDiagnostics
      ml_goals?: GoalDiagnostics | null
      safety_interventions?: number
      arbitration_interventions?: number
    } | null
    io_status: string
  }
  // Optional local HTTP diagnostics; historical NTP sync is not clock admission.
  local_clock?: {
    valid: boolean
    unix_time_s: number | null
    last_ntp_sync_unix_s: number | null
  }
  supervisor: { mode: string; output_ready: boolean }
  outputs: { endpoints: Endpoint[] } | null
  health: {
    wifi: { state: "unknown" | "disconnected" | "ip_ready" }
    storage: {
      backend: "none" | "sd" | "flash"
      sd_mounted: boolean
      write_errors: number
      queue_drops: number
      captured_ms?: number
      last_write_ms?: number | null
    } | null
    profile: {
      active_origin: string
      active_generation: number | null
      stored_generation: number | null
    } | null
  }
}

export type StatusSection = {
  kind?: "output"
  shellyLocator?: string
  meterValidUntil?: number
  rfBinding?: RfBinding
  title: string
  rows: { label: string; value: string; detail?: true }[]
}

export function projectDeviceSections(
  status: StatusSection[],
  meters: StatusSection[]
): StatusSection[] {
  return [...meters, ...status.filter((section) => section.kind === "output")]
}

// An exact configured preset and role/dwell match is evidence of a
// configuration association only, not a physical readback or write grant.
export function matchRfOutputSection(
  sections: readonly StatusSection[],
  device: { driver: string; locator: string; enabled: boolean },
  mappings: readonly { role: string; min_on_ms: number; min_off_ms: number }[]
): StatusSection | undefined {
  if (
    !device.enabled ||
    device.driver !== "rf433.binary_socket" ||
    mappings.length !== 1
  )
    return undefined
  const mapping = mappings[0]
  const matches = sections.filter((section) => {
    const b = section.rfBinding
    return (
      section.kind === "output" &&
      b &&
      device.locator === "socket:" + b.slot &&
      mapping.role === b.role &&
      mapping.min_on_ms === b.min_on_ms &&
      mapping.min_off_ms === b.min_off_ms
    )
  })
  return matches.length === 1 ? matches[0] : undefined
}

const unavailable = "Unavailable"
const stateLabel = (state: SwitchState | null) =>
  state === "on" ? "ON" : state === "off" ? "OFF" : unavailable
const row = (label: string, value: string = unavailable) => ({ label, value })

function measurement(value: Measurement | undefined, unit: string): string {
  if (!value || value.status === "unavailable") return unavailable
  if (value.status === "invalid") return "Invalid"
  if (value.value === null || !Number.isFinite(value.value)) return unavailable
  return (
    value.value.toLocaleString("en-GB", { maximumFractionDigits: 2 }) +
    " " +
    unit +
    (value.status === "stale" ? " · stale" : "")
  )
}

// Air VPD derived only from a fresh semantic temperature/RH pair in the
// same admitted cycle. No leaf temperature assumption or actuator inference.
export function airVpd(
  t: Measurement | undefined,
  rh: Measurement | undefined
): number | null {
  if (
    t?.status !== "fresh" ||
    rh?.status !== "fresh" ||
    t.value === null ||
    rh.value === null ||
    !Number.isFinite(t.value) ||
    !Number.isFinite(rh.value) ||
    t.value < -20 ||
    t.value > 70 ||
    rh.value < 0 ||
    rh.value > 100
  )
    return null
  return (
    0.6108 *
    Math.exp((17.27 * t.value) / (t.value + 237.3)) *
    (1 - rh.value / 100)
  )
}

const policyRoles = [
  ["heater", "Heating"],
  ["cooler", "Cooling"],
  ["exhaust_fan", "Exhaust"],
  ["humidifier", "Humidification"],
  ["dehumidifier", "Dehumidification"],
  ["co2_doser", "CO₂ dosing"],
] as const

function policyLevel(value: unknown): string {
  return typeof value === "number" &&
    Number.isFinite(value) &&
    value >= 0 &&
    value <= 1
    ? (value * 100).toFixed(0) + "%"
    : unavailable
}

const warsawClock = new Intl.DateTimeFormat("en-GB", {
  timeZone: "Europe/Warsaw",
  dateStyle: "short",
  timeStyle: "medium",
})

function clockTime(value: unknown, min: number, max: number): string {
  return typeof value === "number" &&
    Number.isSafeInteger(value) &&
    value >= min &&
    value <= max
    ? warsawClock.format(new Date(value * 1000)) + " · Warsaw"
    : unavailable
}

// Values are projected from the admitted live frame, not browser draft targets.
export function activeControlRows(
  evidence: NativeStatusEvidence | null
): StatusSection["rows"] {
  const input = evidence?.cycle.input
  const decision = evidence?.cycle.decision
  const rows: StatusSection["rows"] = []
  if (input?.targets && input.humidity_mode) {
    const t = input.targets
    rows.push(
      row(
        "Active temperature goal",
        t.temperature_enabled === false ? "Off" : t.air_temperature_c + " °C"
      )
    )
    if (t.humidity_enabled !== false)
      rows.push(
        row(
          "Active humidity goal",
          input.humidity_mode === "rh"
            ? t.relative_humidity_pct + " % RH"
            : t.air_vpd_kpa + " kPa"
        )
      )
    if (t.co2_enabled) rows.push(row("Active CO₂ goal", t.co2_ppm + " ppm"))
  }
  if (input?.measurements.outside_temperature_c) {
    const value = measurement(input.measurements.outside_temperature_c, "°C")
    if (value !== unavailable) rows.push(row("Outside temperature", value))
  }
  if (input?.measurements.outside_humidity_pct) {
    const value = measurement(input.measurements.outside_humidity_pct, "%")
    if (value !== unavailable) rows.push(row("Outside humidity", value))
  }
  if (input?.capabilities) {
    const available = capabilityLabels
      .filter(([key]) => input.capabilities?.[key])
      .map(([, label]) => label)
    rows.push(
      row(
        "Controller capabilities",
        available.length ? available.join(", ") : "No climate output roles"
      )
    )
  }
  for (const [source, goals] of [
    ["Rule", decision?.rule_goals],
    [
      "ML Shadow",
      decision?.mode === "ml_shadow" && decision.runtime_status === "ok"
        ? decision.ml_goals
        : null,
    ],
  ] as const) {
    if (!goals) continue
    for (const [bit, label] of [
      [1, "Temperature"],
      [2, "Humidity"],
      [4, "CO₂"],
    ] as const) {
      if ((goals.disabled & bit) !== 0) continue
      const flags = goalFlags
        .filter(([key]) => key !== "disabled" && (goals[key] & bit) !== 0)
        .map(([, text]) => text)
      if (flags.length)
        rows.push(row(label + " · " + source, flags.join(" · ")))
    }
  }
  return rows
}

const safetyLabels = [
  "Heater unavailable",
  "Cooler unavailable",
  "Exhaust unavailable",
  "Humidifier unavailable",
  "Dehumidifier unavailable",
  "CO₂ doser unavailable",
  "Opposing heating/cooling",
  "Opposing humidification/dehumidification",
  "Required sensor unusable",
  "CO₂ dosing inhibited",
  "High temperature",
  "Low temperature",
  "High humidity",
  "High CO₂",
] as const

export function safetyInterventionRows(
  evidence: NativeStatusEvidence | null
): StatusSection["rows"] {
  const mask = evidence?.cycle.decision?.safety_interventions
  if (mask === undefined) return []
  return [
    row(
      "Safety interventions",
      mask === 0
        ? "None reported in current decision"
        : safetyLabels.filter((_, bit) => (mask & (1 << bit)) !== 0).join(" · ")
    ),
  ]
}

export function recordingState(
  storage:
    NonNullable<NativeStatusEvidence["health"]["storage"]> | null | undefined
): string | null {
  if (!storage) return null
  const backend =
    storage.backend === "sd"
      ? "SD"
      : storage.backend === "flash"
        ? "Flash"
        : "No active storage"
  if (storage.backend === "none") return backend
  if (storage.backend === "sd" && !storage.sd_mounted) return "SD not mounted"
  const last = storage.last_write_ms
  const captured = storage.captured_ms
  const write =
    typeof last === "number" && typeof captured === "number" && last <= captured
      ? " · last write " +
        Math.floor((captured - last) / 1000) +
        " s before snapshot"
      : " · no confirmed write"
  return backend + write
}

function endpointSection(endpoint: Endpoint): StatusSection {
  const request = endpoint.requested
  const attempt = endpoint.attempt
  const last = endpoint.last_successful_command
  const physical = endpoint.physical_observation
  return {
    kind: "output",
    title: "Output " + endpoint.endpoint_id,
    ...(endpoint.rf_binding ? { rfBinding: endpoint.rf_binding } : {}),
    rows: [
      row(
        "Request",
        request
          ? (request.level * 100).toFixed(0) + "% · " + request.source
          : unavailable
      ),
      ...(endpoint.owner_mode
        ? [
            row("Control mode", endpoint.owner_mode.mode.toUpperCase()),
            ...(endpoint.owner_mode.mode === "manual"
              ? [
                  row(
                    "Manual intent",
                    stateLabel(endpoint.owner_mode.manual_requested)
                  ),
                ]
              : []),
          ]
        : []),
      row("Resolution", stateLabel(endpoint.resolved)),
      row(
        "Execution attempt",
        attempt
          ? stateLabel(attempt.command.state) +
              " · " +
              attempt.status +
              " · " +
              attempt.error
          : unavailable
      ),
      row(
        "Last command",
        last
          ? stateLabel(last.state) +
              (last.provenance === "restored"
                ? " · restored"
                : " · current boot")
          : unavailable
      ),
      row(
        "Physical readback",
        physical?.independent
          ? stateLabel(physical.state) + " · independent"
          : unavailable
      ),
    ],
  }
}

// Caller owns current-session and freshness admission. Null must be
// supplied on disconnect, expiry or validation failure; no previous cache.
export function projectNativeStatus(
  evidence: NativeStatusEvidence | null
): StatusSection[] {
  const measurements = evidence?.cycle.input?.measurements
  const vpd = airVpd(
    measurements?.air_temperature_c,
    measurements?.relative_humidity_pct
  )
  const decision = evidence?.cycle.decision
  const storage = evidence?.health.storage
  const profile = evidence?.health.profile
  const endpoints = evidence?.outputs?.endpoints
  const wifi = evidence?.health.wifi.state
  return [
    {
      title: "Sensors",
      rows: [
        row("Temperature", measurement(measurements?.air_temperature_c, "°C")),
        row("Humidity", measurement(measurements?.relative_humidity_pct, "%")),
        row("CO₂", measurement(measurements?.co2_ppm, "ppm")),
        row("Air VPD", vpd === null ? unavailable : vpd.toFixed(2) + " kPa"),
      ],
    },
    {
      title: "Processing",
      rows: [
        row("Mode", decision?.mode),
        row(
          "Decision",
          decision
            ? (decision.authoritative_ml ? "ML" : "Rule") +
                " · " +
                decision.runtime_status
            : unavailable
        ),
        row(
          "Safety status",
          evidence
            ? evidence.supervisor.mode + " · " + evidence.cycle.io_status
            : unavailable
        ),
        row(
          "ML Shadow",
          decision
            ? decision.mode !== "ml_shadow"
              ? "Inactive"
              : decision.authoritative_ml
                ? "Inconsistent data"
                : decision.runtime_status !== "ok"
                  ? "No result · " + decision.runtime_status
                  : decision.ml_safe &&
                      policyRoles.some(
                        ([role]) =>
                          policyLevel(decision.ml_safe?.[role]) !== unavailable
                      )
                    ? "Observation · no control"
                    : unavailable
            : unavailable
        ),
        ...activeControlRows(evidence),
        ...safetyInterventionRows(evidence),
        ...policyRoles.map(([role, label]) => {
          const rule = policyLevel(decision?.rule_safe?.[role])
          const shadow =
            decision?.mode === "ml_shadow" &&
            !decision.authoritative_ml &&
            decision.runtime_status === "ok"
              ? policyLevel(decision.ml_safe?.[role])
              : unavailable
          return {
            ...row(
              label + " (Rule / Shadow)",
              rule === unavailable && shadow === unavailable
                ? unavailable
                : rule + " / " + shadow
            ),
            detail: true as const,
          }
        }),
      ],
    },
    ...(endpoints?.length
      ? endpoints.map(endpointSection)
      : [
          {
            kind: "output" as const,
            title: "Outputs",
            rows: [row("Request"), row("Execution"), row("Physical readback")],
          },
        ]),
    {
      title: "Controller",
      rows: [
        row(
          "Wi-Fi",
          wifi === "ip_ready"
            ? "IP address acquired"
            : wifi === "disconnected"
              ? "Disconnected"
              : unavailable
        ),
        row(
          "SD",
          storage
            ? (storage.sd_mounted ? "Mounted" : "Not mounted") +
                " · " +
                storage.backend +
                " · errors: " +
                storage.write_errors +
                " · dropped: " +
                storage.queue_drops
            : unavailable
        ),
        row(
          "Active profile",
          profile
            ? profile.active_origin +
                " · active: " +
                (profile.active_generation ?? "—") +
                " · stored: " +
                (profile.stored_generation ?? "—")
            : unavailable
        ),
        row(
          "RTC clock",
          evidence?.local_clock?.valid === true
            ? clockTime(evidence.local_clock.unix_time_s, 946684800, 7258118399)
            : evidence?.local_clock?.valid === false
              ? "Invalid"
              : unavailable
        ),
        ...(recordingState(storage) !== null
          ? [row("Logger", recordingState(storage)!)]
          : []),
        row(
          "Last NTP sync (since boot)",
          clockTime(
            evidence?.local_clock?.last_ntp_sync_unix_s,
            1577836800,
            4102444799
          )
        ),
      ],
    },
  ]
}
