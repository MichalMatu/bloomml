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
  const x = (n: number) => 12 + ((n - first) / Math.max(1, last - first)) * 296
  const y = (n: number) =>
    max === min ? 52 : 92 - ((n - min) / (max - min)) * 80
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
        d="M12 12 H308 M12 92 H308"
        stroke="currentColor"
        opacity={0.15}
        fill="none"
      />
      <path d={path} fill="none" stroke="currentColor" strokeWidth={2} />
      {valid.map((p) => (
        <circle key={p.x} cx={x(p.x)} cy={y(p.y)} r={2} fill="currentColor" />
      ))}
      <text x={12} y={110} fontSize={10} fill="currentColor">
        {Math.round((last - first) / 1000)} s earlier
      </text>
      <text x={308} y={110} fontSize={10} fill="currentColor" textAnchor="end">
        Latest
      </text>
    </svg>
  )
}
