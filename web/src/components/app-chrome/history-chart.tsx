import type { HistoryPoint } from "@/domain/native-history"

export function AppHistoryChart({
  points,
  label,
  unit,
}: {
  points: readonly HistoryPoint[]
  label: string
  unit: string
}) {
  const valid = points.filter(
    (p): p is { x: number; y: number } => p.y !== null
  )
  if (!valid.length) return null
  const min = Math.min(...valid.map((p) => p.y))
  const max = Math.max(...valid.map((p) => p.y))
  const first = points[0].x
  const last = points[points.length - 1].x
  const minimumSpan = unit === "ppm" ? 100 : unit === "%" ? 5 : 1
  const span = Math.max(max - min, minimumSpan)
  const bottom = (max + min - span) / 2
  const top = bottom + span
  const x = (n: number) => 42 + ((n - first) / Math.max(1, last - first)) * 266
  const y = (n: number) => 92 - ((n - bottom) / span) * 80
  const axis = (n: number) =>
    n.toLocaleString("en-GB", {
      maximumFractionDigits: unit === "ppm" ? 0 : 1,
      useGrouping: false,
    })
  const seconds = Math.round((last - first) / 1000)
  const earlier =
    seconds >= 60
      ? Math.floor(seconds / 60) + "m " + (seconds % 60) + "s earlier"
      : seconds + "s earlier"
  let path = ""
  let connected = false
  for (const p of points) {
    if (p.y === null) {
      connected = false
      continue
    }
    path += (connected ? " L " : " M ") + x(p.x) + " " + y(p.y)
    connected = true
  }
  return (
    <svg
      role="img"
      aria-label={label + " history chart"}
      viewBox="0 0 320 116"
      width="100%"
    >
      <title>
        {label} · {min}–{max} {unit}
      </title>
      <path
        d="M42 12 H308 M42 52 H308 M42 92 H308"
        stroke="currentColor"
        opacity={0.15}
        fill="none"
      />
      <path d={path} fill="none" stroke="currentColor" strokeWidth={2} />
      {valid.map((p) => (
        <circle key={p.x} cx={x(p.x)} cy={y(p.y)} r={2} fill="currentColor" />
      ))}
      {[top, (top + bottom) / 2, bottom].map((n) => (
        <text
          key={n}
          x={36}
          y={y(n) + 3}
          textAnchor="end"
          fontSize={9}
          fill="currentColor"
        >
          {axis(n)}
        </text>
      ))}
      <text x={42} y={110} fontSize={10} fill="currentColor">
        {earlier}
      </text>
      <text x={308} y={110} fontSize={10} fill="currentColor" textAnchor="end">
        Latest
      </text>
    </svg>
  )
}
