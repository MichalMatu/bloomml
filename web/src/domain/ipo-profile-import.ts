import { validateDeviceProfile as validateLegacyV1 } from "./device-profile"
import type { DeviceProfile as LegacyV1Profile } from "./device-profile"
import { createDefaultIpoProfile } from "./ipo-profile-model"
import type { IpoProfileV2 } from "./ipo-profile-model"
import { validateIpoProfile } from "./ipo-profile-validation"
import { record } from "./ipo-validation-primitives"

export type IpoParseResult =
  | { success: true; profile: IpoProfileV2; migrated: boolean }
  | { success: false; errors: string[] }

export function migrateV1ToV2(value: LegacyV1Profile): IpoProfileV2 {
  const result = createDefaultIpoProfile()
  result.profile_id = value.profile_id
  result.control = structuredClone(value.control)
  const pairs: { v1: string; v2: string }[] = [
    { v1: "tp357_inside", v2: "tp357" },
    { v1: "scd41_inside", v2: "scd41" },
    { v1: "xiaomi_nearby", v2: "xiaomi" },
    { v1: "ds3231_clock", v2: "rtc" },
  ]
  for (const pair of pairs) {
    const old =
      value.hardware.sensors[
        pair.v1 as keyof LegacyV1Profile["hardware"]["sensors"]
      ]
    const target = result.devices.find((d) => d.id === pair.v2)
    if (target && old) target.enabled = old.installed
  }
  for (const [role, id] of [
    ["exhaust_fan", "fan_socket"],
    ["scheduled_light", "lamp_socket"],
    ["humidifier", "humidifier_socket"],
  ] as const) {
    const target = result.devices.find((d) => d.id === id)
    if (target) target.enabled = value.hardware.outputs[role].installed
  }
  return result
}

// Browser-only import limit, deliberately larger than the compact firmware
// limit so formatted v1/v2 drafts can still be imported and edited offline.
export const MAX_IPO_IMPORT_FILE_BYTES = 128 * 1024

export async function readIpoDraftFile(
  file: Pick<File, "size" | "text">,
  options: { allowEmptyDevices?: boolean } = {}
): Promise<IpoParseResult> {
  if (file.size > MAX_IPO_IMPORT_FILE_BYTES)
    return {
      success: false,
      errors: ["Draft exceeds the 128 KiB import limit."],
    }
  try {
    const raw = await file.text()
    return parseIpoJson(raw, options)
  } catch {
    return { success: false, errors: ["Could not read the draft file."] }
  }
}

export function parseIpoJson(
  raw: string,
  options: { allowEmptyDevices?: boolean } = {}
): IpoParseResult {
  let data: unknown
  try {
    data = JSON.parse(raw) as unknown
  } catch {
    return { success: false, errors: ["Invalid JSON."] }
  }
  if (
    record(data) &&
    data.kind === "bloomml.device-profile" &&
    data.schema_version === 1
  ) {
    const errors = validateLegacyV1(data)
    if (errors.length) return { success: false, errors }
    const profile = migrateV1ToV2(data as unknown as LegacyV1Profile)
    const migratedErrors = validateIpoProfile(profile)
    if (migratedErrors.length) return { success: false, errors: migratedErrors }
    return { success: true, profile, migrated: true }
  }
  const errors = validateIpoProfile(data, options)
  if (errors.length) return { success: false, errors }
  return { success: true, profile: data as IpoProfileV2, migrated: false }
}
