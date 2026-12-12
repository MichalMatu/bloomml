// Presentation subset of native-status.v1.draft.schema.json.
// Input must already be validated by the future wire boundary. This is
// not a decoder, connection state, clock authority or command interface.
type Measurement = {
  status: "unavailable" | "invalid" | "fresh" | "stale"
  value: number | null
  age_ms: number | null
}
type SwitchState = "off" | "on"
type Endpoint = {
  endpoint_id: number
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

export type NativeStatusEvidence = {
  cycle: {
    input: {
      measurements: {
        air_temperature_c: Measurement
        relative_humidity_pct: Measurement
        co2_ppm: Measurement
      }
    } | null
    decision: {
      mode: "rule" | "ml_shadow" | "ml_active"
      authoritative_ml: boolean
      runtime_status: string
      rule_safe?: PolicyLevels | null
      ml_safe?: PolicyLevels | null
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
  title: string
  rows: { label: string; value: string; detail?: true }[]
}

export function projectDeviceSections(
  status: StatusSection[],
  meters: StatusSection[]
): StatusSection[] {
  return [...meters, ...status.filter((section) => section.kind === "output")]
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

function endpointSection(endpoint: Endpoint): StatusSection {
  const request = endpoint.requested
  const attempt = endpoint.attempt
  const last = endpoint.last_successful_command
  const physical = endpoint.physical_observation
  return {
    kind: "output",
    title: "Output " + endpoint.endpoint_id,
    rows: [
      row(
        "Request",
        request
          ? (request.level * 100).toFixed(0) + "% · " + request.source
          : unavailable
      ),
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
