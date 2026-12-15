import type { IpoProfileV2 } from "./ipo-profile-model"
import { validateIpoProfile } from "./ipo-profile-validation"

export type IpoParseResult =
  | { success: true; profile: IpoProfileV2 }
  | { success: false; errors: string[] }

// Browser imports can be formatted before the firmware wire is generated.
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
  const errors = validateIpoProfile(data, options)
  if (errors.length) return { success: false, errors }
  return { success: true, profile: data as IpoProfileV2 }
}
