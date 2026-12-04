// The browser owns the HttpOnly session cookie; no token or password storage.
export class NativeSessionExpired extends Error {
  constructor() {
    super("Controller session expired")
  }
}

export function validNativePassword(password: string): boolean {
  const size = new TextEncoder().encode(password).length
  return size >= 16 && size <= 64
}

export async function nativeSession(action: "login" | "logout", password?: string): Promise<void> {
  if (window.location.protocol !== "https:") throw new Error("HTTPS required")
  if (action === "login" && (password === undefined || !validNativePassword(password)))
    throw new Error("Invalid password length")
  const response = await fetch("/api/v1/" + action, {
    method: "POST",
    credentials: "same-origin",
    redirect: "error",
    cache: "no-store",
    signal: AbortSignal.timeout(15000),
    headers: action === "login" ? { "Content-Type": "text/plain;charset=UTF-8" } : undefined,
    body: action === "login" ? password : undefined,
  })
  if (!response.ok || !response.headers.get("content-type")?.includes("application/json"))
    throw new Error("Session request failed")
  const result: unknown = await response.json()
  if (!result || typeof result !== "object" || !("ok" in result) || result.ok !== true)
    throw new Error("Session response invalid")
}
