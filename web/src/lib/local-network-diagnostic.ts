// Credential entry is only offered on an operator-local browser origin.
// This is an application boundary, not a guarantee against browser extensions.
export function isLocalDiagnosticOrigin(
  location: Pick<Location, "hostname" | "protocol">
): boolean {
  return (
    (location.protocol === "http:" || location.protocol === "https:") &&
    ["localhost", "127.0.0.1", "[::1]"].includes(location.hostname)
  )
}

// The board expires a probe ten seconds after completion. The browser does not
// know when that completion happened, so it must never describe a captured
// reading as a current relay state. Locally observed target is optional.
export type LocalProbeTarget = {
  ip: string
  mac: string
  generation: number
  component: number
}
export function probeSnapshotLabel(target: LocalProbeTarget | null): string {
  return target
    ? "Selected channel " +
        target.component +
        " at " +
        target.ip +
        " (Gen " +
        target.generation +
        ")"
    : "Target not verified in this USB session."
}
