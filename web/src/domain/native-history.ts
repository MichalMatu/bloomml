// Read-only projection of the existing growbox-log-v3 SD records.
export const HISTORY_MAX_PAGE_BYTES = 16384
export const HISTORY_MAX_RECORD_BYTES = 1536
export const HISTORY_STALE_MS = 30000

export type HistorySample = {
  uptimeMs: number
  unixSeconds: number | null
  scdTemperature: number | null
  scdHumidity: number | null
  co2: number | null
  tpTemperature: number | null
  tpHumidity: number | null
  xiaomiTemperature: number | null
  xiaomiHumidity: number | null
  consumedTemperature: number | null
  consumedHumidity: number | null
  consumedCo2: number | null
  consumedOutsideTemperature: number | null
  consumedOutsideHumidity: number | null
  activeHumidityTarget: number | null
  activeVpdTarget: number | null
  activeCo2Target: number | null
  activeTemperatureTarget: number | null
  ruleHeating: number | null
  ruleExhaust: number | null
  ruleHumidifier: number | null
  shadowHumidifier: number | null
  shadowExhaust: number | null
  shadowHeating: number | null
  commandHeating: number | null
  commandExhaust: number | null
  commandCooling: number | null
  commandHumidifier: number | null
  commandDehumidifier: number | null
  commandCo2Doser: number | null
}

type NumericFields = Record<string, unknown>
const integer = (value: unknown): value is number =>
  typeof value === "number" && Number.isSafeInteger(value) && value >= 0
const range = (value: unknown, min: number, max: number): number | null =>
  typeof value === "number" &&
  Number.isFinite(value) &&
  value >= min &&
  value <= max
    ? value
    : null

function sensor(value: unknown, scd = false) {
  const absent = { temperature: null, humidity: null, co2: null }
  if (!Array.isArray(value) || value.length !== (scd ? 6 : 4)) return absent
  const age = value[scd ? 5 : 3]
  if (
    value[0] !== 1 ||
    (scd && value[1] !== 1) ||
    !integer(age) ||
    age >= HISTORY_STALE_MS
  )
    return absent
  return {
    temperature: range(value[scd ? 2 : 1], -20, 70),
    humidity: range(value[scd ? 3 : 2], 0, 100),
    co2: scd ? range(value[4], 250, 5000) : null,
  }
}

export function projectHistorySample(record: unknown): HistorySample | null {
  if (!record || typeof record !== "object" || Array.isArray(record))
    return null
  const r = record as NumericFields
  if (r.t !== "s" || r.v !== 3 || !integer(r.u)) return null
  const scd = sensor(r.scd, true)
  const tp = sensor(r.tp)
  const xm = sensor(r.xm)
  const cl = Array.isArray(r.cl) && r.cl.length === 6 ? r.cl : null
  const ml = Array.isArray(r.ml) && r.ml.length === 7 ? r.ml : null
  const execution = Array.isArray(r.c) && r.c.length === 10 ? r.c : null
  const mask = integer(r.ek) && r.ek <= 63 ? r.ek : 0
  const cg = cl && Array.isArray(r.cg) && r.cg.length === 8 ? r.cg : null
  const cgMask = cg && integer(cg[0]) && cg[0] <= 127 ? cg[0] : 0
  const joint = (index: number, min: number, max: number) =>
    cg && (cgMask & (1 << (index - 1))) ? range(cg[index], min, max) : null
  const percent = (value: unknown) => {
    const level = range(value, 0, 1)
    return level === null ? null : level * 100
  }
  return {
    uptimeMs: r.u,
    unixSeconds:
      integer(r.x) && r.x >= 946684800 && r.x <= 7258118399 ? r.x : null,
    scdTemperature: scd.temperature,
    scdHumidity: scd.humidity,
    co2: scd.co2,
    tpTemperature: tp.temperature,
    tpHumidity: tp.humidity,
    xiaomiTemperature: xm.temperature,
    xiaomiHumidity: xm.humidity,
    consumedTemperature: cl?.[0] === 1 ? range(cl[1], -20, 70) : null,
    consumedHumidity: joint(1, 0, 100),
    consumedCo2: joint(2, 250, 5000),
    consumedOutsideTemperature: joint(3, -20, 70),
    consumedOutsideHumidity: joint(4, 0, 100),
    activeHumidityTarget: (cgMask & 48) === 48 ? null : joint(5, 0, 100),
    activeVpdTarget: (cgMask & 48) === 48 ? null : joint(6, 0, 10),
    activeCo2Target: joint(7, 250, 5000),
    activeTemperatureTarget: cl?.[2] === 1 ? range(cl[3], 10, 40) : null,
    ruleHeating: cl ? percent(cl[4]) : null,
    ruleExhaust: cl && ml ? percent(ml[3]) : null,
    ruleHumidifier: cl && ml ? percent(ml[4]) : null,
    shadowHumidifier: cl && ml?.[0] === 1 ? percent(ml[6]) : null,
    shadowExhaust: cl && ml?.[0] === 1 ? percent(ml[5]) : null,
    shadowHeating: cl && ml?.[0] === 1 ? percent(cl[5]) : null,
    commandHeating: execution && mask & 1 ? percent(execution[4]) : null,
    commandExhaust: execution && mask & 4 ? percent(execution[6]) : null,
    commandCooling: execution && mask & 2 ? percent(execution[5]) : null,
    commandHumidifier: execution && mask & 8 ? percent(execution[7]) : null,
    commandDehumidifier: execution && mask & 16 ? percent(execution[8]) : null,
    commandCo2Doser: execution && mask & 32 ? percent(execution[9]) : null,
  }
}

export type HistoryRecord =
  | { kind: "sample"; sample: HistorySample }
  | { kind: "gap" }
  | { kind: "session" }
  | { kind: "health" }

// Caller provides a bounded page starting and ending at record boundaries.
// Reject partial/oversized input; malformed records remain explicit gaps.
export function parseHistoryPage(page: string): HistoryRecord[] {
  if (
    new TextEncoder().encode(page).length > HISTORY_MAX_PAGE_BYTES ||
    (page.length && !page.endsWith("\n"))
  )
    throw new Error("Invalid history page")
  if (!page.length) return []
  return page
    .slice(0, -1)
    .split("\n")
    .map((line) => {
      if (new TextEncoder().encode(line).length > HISTORY_MAX_RECORD_BYTES)
        return { kind: "gap" }
      try {
        const record: unknown = JSON.parse(line)
        if (!record || typeof record !== "object" || Array.isArray(record))
          return { kind: "gap" }
        const r = record as NumericFields
        if (r.t === "session" && r.schema === "growbox-log-v3")
          return { kind: "session" }
        if (r.t === "h" && r.v === 3) return { kind: "health" }
        const sample = projectHistorySample(r)
        return sample ? { kind: "sample", sample } : { kind: "gap" }
      } catch {
        return { kind: "gap" }
      }
    })
}

export const historyMetrics = [
  { key: "consumedTemperature", label: "Controller · Temperature", unit: "°C" },
  { key: "consumedHumidity", label: "Controller · Humidity", unit: "% RH" },
  { key: "consumedCo2", label: "Controller · CO₂", unit: "ppm" },
  { key: "consumedOutsideTemperature", label: "Controller · Outside temperature", unit: "°C" },
  { key: "consumedOutsideHumidity", label: "Controller · Outside humidity", unit: "% RH" },
  { key: "activeHumidityTarget", label: "Controller · RH target", unit: "% RH" },
  { key: "activeVpdTarget", label: "Controller · VPD target", unit: "kPa" },
  { key: "activeCo2Target", label: "Controller · CO₂ target", unit: "ppm" },
  {
    key: "activeTemperatureTarget",
    label: "Controller · Active target",
    unit: "°C",
  },
  { key: "ruleHeating", label: "Rule · Heating decision", unit: "%" },
  { key: "ruleExhaust", label: "Rule · Exhaust decision", unit: "%" },
  { key: "shadowExhaust", label: "ML Shadow · Exhaust decision", unit: "%" },
  { key: "shadowHeating", label: "ML Shadow · Heating decision", unit: "%" },
  { key: "commandHeating", label: "Heating · Command projection", unit: "%" },
  { key: "commandExhaust", label: "Exhaust · Command projection", unit: "%" },
  { key: "ruleHumidifier", label: "Rule · Humidification decision", unit: "%" },
  { key: "shadowHumidifier", label: "ML Shadow · Humidification decision", unit: "%" },
  { key: "commandCooling", label: "Cooling · Command projection", unit: "%" },
  { key: "commandHumidifier", label: "Humidification · Command projection", unit: "%" },
  { key: "commandDehumidifier", label: "Dehumidification · Command projection", unit: "%" },
  { key: "commandCo2Doser", label: "CO₂ dosing · Command projection", unit: "%" },
  { key: "scdTemperature", label: "SCD41 · Temperature", unit: "°C" },
  { key: "scdHumidity", label: "SCD41 · Humidity", unit: "%" },
  { key: "co2", label: "SCD41 · CO₂", unit: "ppm" },
  { key: "tpTemperature", label: "TP357 · Temperature", unit: "°C" },
  { key: "tpHumidity", label: "TP357 · Humidity", unit: "%" },
  { key: "xiaomiTemperature", label: "Xiaomi · Temperature", unit: "°C" },
  { key: "xiaomiHumidity", label: "Xiaomi · Humidity", unit: "%" },
] as const
export type HistoryMetric = (typeof historyMetrics)[number]["key"]
export type HistoryPoint = { x: number; y: number | null }

// Use session-relative monotonic uptime, not unverified wall clock.
// Never join across malformed records, resets, missing samples or long gaps.
export function historySeries(
  records: readonly HistoryRecord[],
  key: HistoryMetric,
  windowMs: number
): HistoryPoint[] {
  const samples = records.filter(
    (r): r is Extract<HistoryRecord, { kind: "sample" }> => r.kind === "sample"
  )
  const end = samples.at(-1)?.sample.uptimeMs
  if (end === undefined) return []
  let points: HistoryPoint[] = []
  let previous: number | null = null
  let broken = false
  for (const record of records) {
    if (record.kind === "session") {
      points = []
      previous = null
      broken = false
      continue
    }
    if (record.kind === "gap") {
      broken = true
      continue
    }
    if (record.kind !== "sample") continue
    const t = record.sample.uptimeMs
    if (previous !== null && t <= previous) {
      points = []
      previous = null
      broken = false
    }
    if (t <= end && t >= end - windowMs) {
      if (previous !== null && (broken || t - previous > HISTORY_STALE_MS))
        points.push({ x: (previous + t) / 2, y: null })
      points.push({ x: t, y: record.sample[key] })
    }
    previous = t
    broken = false
  }
  return points
}
