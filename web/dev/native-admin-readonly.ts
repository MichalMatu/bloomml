import {
  parseShellyAddress,
  SHELLY_CHANNEL_CAPACITY,
} from "../src/domain/native-output-address"
import { validHistoryCursor } from "../src/domain/native-history-client"
import type { IncomingMessage, ServerResponse } from "node:http"
import { isIP } from "node:net"
import type { Plugin } from "vite"

const readPaths = new Set([
  "/api/v1/status",
  "/api/v1/release",
  "/api/v1/shelly",
  "/api/v1/network",
  "/api/v1/network/scan",
  "/api/v1/ble/discovery",
  "/api/v1/history/recent",
])

export function controllerOrigin(value: string): string {
  const url = new URL(value)
  const octets = url.hostname.split(".").map(Number)
  const privateAddress =
    octets[0] === 10 ||
    (octets[0] === 172 && octets[1] >= 16 && octets[1] <= 31) ||
    (octets[0] === 192 && octets[1] === 168)
  if (
    url.protocol !== "http:" ||
    isIP(url.hostname) !== 4 ||
    !privateAddress ||
    url.username ||
    url.password ||
    url.port ||
    url.pathname !== "/" ||
    url.search ||
    url.hash
  )
    throw new Error("BLOOMML_CONTROLLER_URL must be a private IPv4 HTTP origin")
  return url.origin
}

function jsonResponse(res: ServerResponse, status: number, body: unknown) {
  res.statusCode = status
  res.setHeader("Content-Type", "application/json")
  res.setHeader("Cache-Control", "no-store")
  res.end(JSON.stringify(body))
}

export function readonlyControllerMiddleware(
  origin: string,
  upstream = fetch,
  ownerControl = false
) {
  return async (
    req: IncomingMessage,
    res: ServerResponse,
    next: () => void
  ) => {
    const path = req.url ?? ""
    if (!path.startsWith("/api/")) return next()
    const host = req.headers.host ?? ""
    if (
      !["127.0.0.1", "::1", "::ffff:127.0.0.1"].includes(
        req.socket.remoteAddress ?? ""
      ) ||
      !/^(?:localhost|127\.0\.0\.1|\[::1\])(?::\d+)?$/.test(host) ||
      (req.headers.origin && req.headers.origin !== "http://" + host)
    )
      return jsonResponse(res, 403, { error: "Local preview only" })
    if (path === "/api/v1/owner/client" && req.method === "GET") {
      return jsonResponse(res, ownerControl ? 200 : 403, {
        enabled: ownerControl,
      })
    }
    if (
      ownerControl &&
      (path === "/api/v1/owner/profile" || path === "/api/v1/owner/output")
    ) {
      // Only a same-origin local trusted client may forward an already signed
      // binary request. No secret, password or bearer token on this bridge.
      const rawLength = req.headers["content-length"]
      const length =
        typeof rawLength === "string" && /^\d+$/.test(rawLength)
          ? Number(rawLength)
          : 0
      if (
        req.method !== "POST" ||
        req.headers.origin !== "http://" + host ||
        req.headers["content-type"] !== "application/octet-stream" ||
        req.headers["transfer-encoding"] ||
        !Number.isSafeInteger(length) ||
        length < 32 ||
        length > 32900
      )
        return jsonResponse(res, 403, { error: "Invalid signed owner request" })
      try {
        const chunks: Buffer[] = []
        let size = 0
        for await (const chunk of req) {
          const bytes = Buffer.from(chunk)
          size += bytes.length
          if (size > length) throw new Error("Oversize owner request")
          chunks.push(bytes)
        }
        if (size !== length) throw new Error("Truncated owner request")
        const response = await upstream(origin + path, {
          method: "POST",
          headers: {
            "Content-Type": "application/octet-stream",
            Accept: "application/json",
          },
          body: Buffer.concat(chunks),
          credentials: "omit",
          redirect: "error",
          signal: AbortSignal.timeout(4500),
        })
        if (!response.ok)
          return jsonResponse(res, response.status, {
            error: "Owner request rejected",
          })
        if (
          !response.headers.get("content-type")?.includes("application/json") ||
          !response.body
        )
          throw new Error("Invalid owner response")
        const reader = response.body.getReader()
        const result: Uint8Array[] = []
        let received = 0
        try {
          for (;;) {
            const { value, done } = await reader.read()
            if (done) break
            received += value.byteLength
            if (received > 4096) {
              await reader.cancel()
              throw new Error("Oversize owner response")
            }
            result.push(value)
          }
        } finally {
          reader.releaseLock()
        }
        return jsonResponse(
          res,
          response.status,
          JSON.parse(Buffer.concat(result).toString("utf8"))
        )
      } catch {
        // An unavailable response is not evidence that a command did not run.
        return jsonResponse(res, 502, {
          error: "Result unknown; read status before any retry",
        })
      }
    }
    if (
      req.method !== "GET" ||
      !readPaths.has(path) ||
      req.headers["transfer-encoding"] ||
      (req.headers["content-length"] && req.headers["content-length"] !== "0")
    ) {
      return jsonResponse(res, 403, { error: "Read-only preview" })
    }
    const requested = req.headers["x-bloomml-shelly-locators"]
    if (
      requested !== undefined &&
      (path !== "/api/v1/shelly" ||
        typeof requested !== "string" ||
        requested.length > 192 ||
        requested.split(",").length > SHELLY_CHANNEL_CAPACITY ||
        !requested.split(",").every((v) => !!parseShellyAddress(v)))
    ) {
      return jsonResponse(res, 403, { error: "Invalid meter lookup" })
    }
    const history = path === "/api/v1/history/recent"
    const cursor = req.headers["x-bloomml-history-cursor"]
    if (cursor !== undefined &&
        (!history || typeof cursor !== "string" || !validHistoryCursor(cursor))) {
      return jsonResponse(res, 403, { error: "Invalid history cursor" })
    }
    try {
      const contentType = history ? "application/x-ndjson" : "application/json"
      const response = await upstream(origin + path, {
        method: "GET",
        headers: {
          Accept: contentType,
          ...(requested ? { "X-BloomML-Shelly-Locators": requested } : {}),
          ...(cursor ? { "X-BloomML-History-Cursor": cursor } : {}),
        },
        credentials: "omit",
        redirect: "error",
        signal: AbortSignal.timeout(3500),
      })
      if (history && response.status === 503)
        return jsonResponse(res, 503, { error: "SD history not ready" })
      if (
        !response.ok ||
        !response.headers.get("content-type")?.includes(contentType) ||
        !response.body
      )
        throw new Error("Invalid upstream response")
      const reader = response.body.getReader()
      const chunks: Uint8Array[] = []
      let size = 0
      try {
        for (;;) {
          const { value, done } = await reader.read()
          if (done) break
          size += value.byteLength
          if (size > (history ? 16384 : 65536)) {
            await reader.cancel()
            throw new Error("Upstream response too large")
          }
          chunks.push(value)
        }
      } finally {
        reader.releaseLock()
      }
      if (history) {
        const page = response.headers.get("X-BloomML-History-Page")
        const older = response.headers.get("X-BloomML-History-Older")
        if ((cursor && (page !== cursor || !older)) ||
            (older !== null && older !== "end" && older !== "unavailable" &&
             !validHistoryCursor(older)))
          throw new Error("Invalid upstream history cursor")
        res.statusCode = 200
        if (cursor) res.setHeader("X-BloomML-History-Page", cursor)
        if (older !== null) res.setHeader("X-BloomML-History-Older", older)
        res.setHeader("Content-Type", contentType)
        res.setHeader("Cache-Control", "no-store")
        res.end(Buffer.concat(chunks))
        return
      }
      const data: unknown = JSON.parse(Buffer.concat(chunks).toString("utf8"))
      // The local preview never grants setup or mutation authority.
      if (
        path === "/api/v1/network" &&
        data &&
        typeof data === "object" &&
        !Array.isArray(data)
      ) {
        const network = data as Record<string, unknown>
        network.setup_access = false
        network.configuration_available = false
      }
      jsonResponse(res, 200, data)
    } catch {
      jsonResponse(res, 502, { error: "Controller unavailable" })
    }
  }
}

export function readonlyControllerPlugin(
  value: string,
  ownerControl = false
): Plugin {
  const origin = controllerOrigin(value)
  return {
    name: "bloomml-native-admin-readonly-controller",
    apply: "serve",
    configureServer(server) {
      server.middlewares.use(
        readonlyControllerMiddleware(origin, fetch, ownerControl)
      )
    },
  }
}
