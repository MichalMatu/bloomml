// Minimal structural view keeps this hardware catalog independent of the IPO graph.
type Device = { id: string; driver: string; locator: string }

// Fixed hardware records, not physical admission or semantic roles.
// Keep in parity with Rf433HardwareConfig.h (verified in targeted test).
export const RF_PRESETS = [
  {
    locator: "socket:1",
    label: "Socket 1",
    on: 906118656,
    off: 1040336384,
    bits: 32,
    protocol: 2,
    repeat: 10,
    pulseUs: 575,
  },
  {
    locator: "socket:2",
    label: "Socket 2",
    on: 235030016,
    off: 16926208,
    bits: 32,
    protocol: 2,
    repeat: 10,
    pulseUs: 560,
  },
  {
    locator: "socket:3",
    label: "Socket 3",
    on: 637683200,
    off: 771900928,
    bits: 32,
    protocol: 2,
    repeat: 10,
    pulseUs: 560,
  },
] as const

export function availableRfPresets(devices: readonly Device[], id?: string) {
  return RF_PRESETS.filter(
    (p) =>
      !devices.some(
        (d) =>
          d.id !== id &&
          d.driver === "rf433.binary_socket" &&
          d.locator === p.locator
      )
  )
}
