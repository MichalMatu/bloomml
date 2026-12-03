export type SocketRole = "fan" | "lamp" | "humidifier"
export type SocketState = "on" | "off"
export interface KnownSocket {
  role: SocketRole
  endpoint: number
  label: string
}

export interface SocketReport {
  mode: string
  status: number
  pending: boolean
  rawResult: boolean
  rawEndpoint: number
  rawState: number
  txStatus: number
  txError: number
  identifying: boolean
  identifyEndpoint: number
  completed: number
}

export interface DeviceIdentity {
  firmware: string
  bootId: string
  automaticLocked: boolean
  rfReady: boolean
}

export interface SerialPortLike {
  readable: ReadableStream<Uint8Array> | null
  writable: WritableStream<Uint8Array> | null
  open(options: { baudRate: number }): Promise<void>
  close(): Promise<void>
}

export function browserSerial() {
  return (
    navigator as Navigator & {
      serial?: { requestPort(): Promise<SerialPortLike> }
    }
  ).serial
}

const line = (response: string, prefix: string): string => {
  const match = response
    .split(/\r?\n/)
    .filter((value) => value.startsWith(prefix))
  if (match.length !== 1)
    throw new Error("Incomplete or ambiguous controller response.")
  return match[0]
}

function fields(response: string, prefix: string): Record<string, string> {
  const result: Record<string, string> = {}
  for (const token of line(response, prefix)
    .slice(prefix.length)
    .trim()
    .split(/\s+/)) {
    const [key, value, extra] = token.split("=")
    if (!key || !value || extra !== undefined || key in result)
      throw new Error("Invalid controller response.")
    result[key] = value
  }
  return result
}
function integer(
  values: Record<string, string>,
  key: string,
  max = 65535
): number {
  const value = values[key]
  if (!value || !/^\d+$/.test(value) || Number(value) > max)
    throw new Error("Invalid value " + key)
  return Number(value)
}
function flag(values: Record<string, string>, key: string) {
  return integer(values, key, 1) === 1
}

export function parseIdentity(response: string): DeviceIdentity {
  const values = fields(response, "status ")
  if (
    !/^[0-9a-f]{40}$/.test(values.firmware_sha ?? "") ||
    !/^[0-9a-f]{8}$/.test(values.boot_id ?? "")
  )
    throw new Error("BloomML firmware not recognized.")
  return {
    firmware: values.firmware_sha,
    bootId: values.boot_id,
    automaticLocked: values.outputs === "fake-locked",
    rfReady: flag(values, "rf_ready"),
  }
}

export function parseSocketReport(response: string): SocketReport {
  const m = fields(response, "maintenance ")
  const i = fields(response, "socket_identify ")
  const mode = m.mode
  if (
    ![
      "boot-locked",
      "arming",
      "automatic",
      "recovering",
      "disabled",
      "fault-locked",
      "maintenance-locked",
    ].includes(mode) ||
    m.physical_state !== "unknown" ||
    i.physical_state !== "unknown" ||
    integer(i, "total", 8) !== 8
  )
    throw new Error("Unsupported controller state.")
  return {
    mode,
    status: integer(m, "status", 9),
    pending: ["enter_pending", "exit_pending", "rearm_pending", "raw_pending"]
      .map((key) => flag(m, key))
      .some(Boolean),
    rawResult: flag(m, "raw_result"),
    rawEndpoint: integer(m, "raw_endpoint"),
    rawState: integer(m, "raw_state", 1),
    txStatus: integer(m, "tx_status", 2),
    txError: integer(m, "tx_error", 5),
    identifying: flag(i, "active"),
    identifyEndpoint: integer(i, "endpoint"),
    completed: integer(i, "completed", 8),
  }
}

export function parseKnownSockets(response: string): KnownSocket[] {
  const sockets: KnownSocket[] = []
  for (const row of response.split(/\r?\n/)) {
    const m =
      /^\s+(fan|lamp|humidifier) label=remote_socket_([1-3]) on=\d+\/\S+ off=\d+\/\S+ bits=\d+ protocol=\d+ pulse_us=\d+ repeat=\d+ status=.+$/.exec(
        row
      )
    if (m)
      sockets.push({
        role: m[1] as SocketRole,
        endpoint: Number(m[2]),
        label: "remote_socket_" + m[2],
      })
  }
  if (
    sockets.length !== 3 ||
    new Set(sockets.map((s) => s.role)).size !== 3 ||
    new Set(sockets.map((s) => s.endpoint)).size !== 3
  )
    throw new Error("Firmware socket registry not recognized.")
  return sockets.sort((a, b) => a.endpoint - b.endpoint)
}

export function canControl(
  identity: DeviceIdentity,
  report: SocketReport
): boolean {
  return (
    identity.automaticLocked &&
    identity.rfReady &&
    report.mode === "maintenance-locked" &&
    !report.pending &&
    !report.identifying &&
    report.status !== 8 &&
    report.status !== 9
  )
}

const accepted = (response: string, prefix: string) => {
  const v = fields(response, prefix)
  if (!flag(v, "accepted")) throw new Error("Controller rejected the command.")
  return v
}

// Only the installed, native-qualified no-echo firmware is admitted for
// secret entry. Other versions must qualify the private protocol first.
export const PRIVATE_WIFI_FIRMWARE = "594a703946f4376ac2b12f3fbcdf08c5c2268342"

export function encodePrivateWifiFrame(
  ssid: string,
  password: string
): Uint8Array {
  const name = new TextEncoder().encode(ssid)
  const key = new TextEncoder().encode(password)
  try {
    if (
      name.length < 1 ||
      name.length > 32 ||
      name.includes(0) ||
      key.length < 8 ||
      key.length > 63 ||
      key.some((byte) => byte < 32 || byte > 126)
    )
      throw new Error("Invalid Wi-Fi credentials.")
    const frame = new Uint8Array(2 * (name.length + key.length) + 2)
    const hex = "0123456789ABCDEF"
    let offset = 0
    const append = (bytes: Uint8Array) => {
      for (const byte of bytes) {
        frame[offset++] = hex.charCodeAt(byte >> 4)
        frame[offset++] = hex.charCodeAt(byte & 15)
      }
    }
    append(name)
    frame[offset++] = 32
    append(key)
    frame[offset] = 10
    return frame
  } finally {
    name.fill(0)
    key.fill(0)
  }
}

export function parseWifiStatus(response: string) {
  const values = fields(response, "wifi ")
  const state = values.state
  const ready = flag(values, "ready")
  if (
    !["idle", "queued", "initializing", "started", "failed"].includes(state) ||
    (ready && state !== "started")
  )
    throw new Error("Unsupported Wi-Fi status.")
  return { state, ready }
}

export function formatShellyProbe(
  ip: string,
  mac: string,
  generation: number,
  component: number
) {
  const parts = ip.split(".")
  if (
    parts.length !== 4 ||
    parts.some((p) => !/^(0|[1-9]\d{0,2})$/.test(p) || Number(p) > 255)
  )
    throw new Error("Invalid IPv4 address.")
  const [a, b, c, d] = parts.map(Number)
  if (
    !(
      a === 10 ||
      (a === 172 && b >= 16 && b <= 31) ||
      (a === 192 && b === 168)
    ) ||
    d === 0 ||
    d === 255
  )
    throw new Error("A private unicast IPv4 address is required.")
  if (!/^(?:[0-9a-f]{2}:){5}[0-9a-f]{2}$|^[0-9a-f]{12}$/i.test(mac))
    throw new Error("Invalid device MAC.")
  const id = mac.replaceAll(":", "").toUpperCase()
  if (id === "000000000000" || (parseInt(id.slice(0, 2), 16) & 1) !== 0)
    throw new Error("A unicast device MAC is required.")
  if (
    (generation !== 3 && generation !== 4) ||
    !Number.isInteger(component) ||
    component < 0 ||
    component > 3 ||
    (generation === 3 && component !== 0)
  )
    throw new Error("Invalid Shelly channel.")
  return (
    [a, b, c, d]
      .map((n) => n.toString(16).padStart(2, "0"))
      .join("")
      .toUpperCase() +
    " " +
    id +
    " " +
    generation +
    " " +
    component
  )
}

export function parseShellyStatus(response: string) {
  const v = fields(response, "shelly ")
  const available = flag(v, "available")
  const powerAvailable = flag(v, "power_available")
  const state = v.state
  const relay = v.relay
  if (
    !["idle", "identity", "channel", "completed", "failed", "expired"].includes(
      state
    ) ||
    available !== (state === "completed") ||
    (available ? !["on", "off"].includes(relay) : relay !== "unknown") ||
    (powerAvailable && !available) ||
    !/^-?\d+(?:\.\d+)?$/.test(v.power_w ?? "") ||
    !Number.isFinite(Number(v.power_w))
  )
    throw new Error("Invalid Shelly status.")
  return {
    state,
    available,
    relay,
    power: powerAvailable ? Number(v.power_w) : null,
  }
}

type Waiter = {
  requirePrompt: boolean
  privateReply: boolean
  pattern: RegExp
  data: string
  timer: ReturnType<typeof setTimeout>
  resolve: (value: string) => void
  reject: (error: Error) => void
}

export class SocketConsole {
  private reader: ReadableStreamDefaultReader<Uint8Array> | null = null
  private writer: WritableStreamDefaultWriter<Uint8Array> | null = null
  private waiter: Waiter | null = null
  private pump: Promise<void> | null = null
  private closed = false
  private operationActive = false
  private port: SerialPortLike
  private identity: DeviceIdentity | null = null
  private sockets: KnownSocket[] = []

  constructor(port: SerialPortLike) {
    this.port = port
  }

  private async exclusive<T>(operation: () => Promise<T>): Promise<T> {
    if (this.closed || this.operationActive)
      throw new Error("USB session unavailable or busy.")
    this.operationActive = true
    try {
      return await operation()
    } catch (error) {
      // After ambiguous transport/protocol evidence, require a new session.
      // No automatic retransmission, especially for physical commands.
      await this.close()
      throw error
    } finally {
      this.operationActive = false
    }
  }

  async connect() {
    return this.exclusive(() => this.connectInternal())
  }

  private async connectInternal() {
    await this.port.open({ baudRate: 115200 })
    if (this.closed) {
      await this.port.close()
      throw new Error("USB connection cancelled.")
    }
    if (!this.port.readable || !this.port.writable)
      throw new Error("Cannot open USB port.")
    this.reader = this.port.readable.getReader()
    this.writer = this.port.writable.getWriter()
    this.pump = this.readLoop()
    const snapshot = await this.refreshInternal()
    const response = await this.request(
      "rf list",
      /repeat=\d+ status=[^\r\n]+\r?\n/
    )
    this.sockets = parseKnownSockets(response)
    return { ...snapshot, sockets: this.sockets }
  }

  private fail(error: Error) {
    const pending = this.waiter
    this.waiter = null
    if (pending) {
      clearTimeout(pending.timer)
      pending.reject(error)
    }
  }

  private async readLoop() {
    const decoder = new TextDecoder()
    try {
      while (this.reader && !this.closed) {
        const { value, done } = await this.reader.read()
        if (done) break
        const w = this.waiter
        const chunk = decoder.decode(value, { stream: true })
        if (!w) continue
        w.data += chunk
        if (w.data.length > 65536)
          throw new Error("Controller response too long.")
        // eslint-disable-next-line no-control-regex -- ESP-IDF ANSI SGR only
        const clean = w.data.replace(/\x1b\[[0-9;]*m/g, "")
        const match = w.pattern.exec(clean)
        if (
          match &&
          (!w.requirePrompt ||
            clean.indexOf("growbox> ", match.index + match[0].length) !== -1)
        ) {
          this.waiter = null
          clearTimeout(w.timer)
          // Private replies are never returned as raw console text.
          w.resolve(
            w.privateReply
              ? match[0]
              : w.requirePrompt
                ? clean.slice(
                    0,
                    clean.indexOf("growbox> ", match.index + match[0].length)
                  )
                : match[0]
          )
          w.data = ""
        }
      }
      this.fail(new Error("USB connection ended."))
    } catch (error) {
      this.fail(error instanceof Error ? error : new Error("USB error."))
    } finally {
      this.closed = true
    }
  }

  private async request(command: string, pattern: RegExp): Promise<string> {
    return this.requestBytes(new TextEncoder().encode(command + "\n"), pattern)
  }

  private async requestBytes(
    bytes: Uint8Array,
    pattern: RegExp,
    requirePrompt = true,
    privateReply = false
  ): Promise<string> {
    if (!this.writer || this.closed || this.waiter)
      throw new Error("Port unavailable or busy.")
    const response = new Promise<string>((resolve, reject) => {
      const timer = setTimeout(() => {
        this.closed = true
        this.fail(new Error("No response. Physical state unknown; reconnect."))
      }, 7000)
      this.waiter = {
        pattern,
        data: "",
        timer,
        resolve,
        reject,
        requirePrompt,
        privateReply,
      }
    })
    // Attach the rejection handler before awaiting the asynchronous writer.
    const write = this.writer.write(bytes)
    try {
      const [result] = await Promise.all([response, write])
      return result
    } catch (error) {
      this.closed = true
      this.fail(new Error("USB transaction interrupted."))
      throw error
    }
  }

  async refresh() {
    return this.exclusive(() => this.refreshInternal())
  }

  private async refreshInternal() {
    const response = await this.request(
      "status",
      /socket_identify active=[^\r\n]+\r?\n/
    )
    const identity = parseIdentity(response)
    if (
      this.identity &&
      (this.identity.bootId !== identity.bootId ||
        this.identity.firmware !== identity.firmware)
    )
      throw new Error("Controller restarted. Reconnect.")
    this.identity = identity
    return { identity, report: parseSocketReport(response) }
  }

  private async verifyPrivateFirmware() {
    const { identity } = await this.refreshInternal()
    if (
      !identity.automaticLocked ||
      identity.rfReady ||
      identity.firmware !== PRIVATE_WIFI_FIRMWARE
    )
      throw new Error(
        "Private network diagnostics unavailable on this firmware."
      )
  }

  private async wifiStatusInternal() {
    return parseWifiStatus(
      await this.request("wifi status", /wifi state=[^\r\n]+\r?\n/)
    )
  }

  async wifiStatus() {
    return this.exclusive(async () => {
      await this.verifyPrivateFirmware()
      return this.wifiStatusInternal()
    })
  }

  async provisionWifi(ssid: string, password: string) {
    return this.exclusive(async () => {
      const frame = encodePrivateWifiFrame(ssid, password)
      try {
        await this.verifyPrivateFirmware()
        const before = await this.wifiStatusInternal()
        if (before.state !== "idle" || before.ready)
          throw new Error(
            "Wi-Fi provisioning requires a fresh controller boot."
          )
        const armed = await this.requestBytes(
          new TextEncoder().encode("wifi provision\n"),
          /wifi (?:private input ready; send one frame followed by LF|provisioning unavailable)\r?\n/,
          false,
          true
        )
        if (!armed.startsWith("wifi private input ready;"))
          throw new Error("Private input unavailable. Restart the controller.")
        const reply = await this.requestBytes(
          frame,
          /wifi provisioning (?:queued|rejected)\r?\n/,
          true,
          true
        )
        if (!reply.startsWith("wifi provisioning queued"))
          throw new Error("Wi-Fi provisioning rejected.")
        return this.wifiStatusInternal()
      } finally {
        frame.fill(0)
      }
    })
  }

  private async shellyStatusInternal() {
    return parseShellyStatus(
      await this.request("shelly status", /shelly state=[^\r\n]+\r?\n/)
    )
  }

  async shellyStatus() {
    return this.exclusive(async () => {
      await this.verifyPrivateFirmware()
      return this.shellyStatusInternal()
    })
  }

  async probeShelly(
    ip: string,
    mac: string,
    generation: number,
    component: number
  ) {
    return this.exclusive(async () => {
      const target = formatShellyProbe(ip, mac, generation, component)
      await this.verifyPrivateFirmware()
      if (
        !(await this.wifiStatusInternal()).ready ||
        (await this.shellyStatusInternal()).state !== "idle"
      )
        throw new Error(
          "A connected Wi-Fi and unused diagnostic probe are required."
        )
      const reply = await this.request(
        "shelly probe " + target,
        /shelly probe (?:accepted|rejected)\r?\n/
      )
      const acknowledgements = reply.match(
        /^shelly probe (?:accepted|rejected)\r?$/gm
      )
      if (
        acknowledgements?.length !== 1 ||
        acknowledgements[0].trim() !== "shelly probe accepted"
      )
        throw new Error("Shelly probe rejected or ambiguous.")
      // Only status reads follow the one-shot probe. Never repeat the probe.
      const deadline = performance.now() + 12000
      for (;;) {
        await this.verifyPrivateFirmware()
        const result = await this.shellyStatusInternal()
        if (result.state === "idle")
          throw new Error("Unexpected idle probe after acknowledgement.")
        if (result.state !== "identity" && result.state !== "channel")
          return result
        const remaining = deadline - performance.now()
        if (remaining <= 0)
          throw new Error("Shelly read timed out. Result unknown; reconnect.")
        await new Promise<void>((resolve) =>
          setTimeout(resolve, Math.min(250, remaining))
        )
      }
    })
  }

  async enterMaintenance() {
    return this.exclusive(() => this.enterMaintenanceInternal())
  }

  private async enterMaintenanceInternal() {
    const { identity, report } = await this.refreshInternal()
    if (
      !identity.automaticLocked ||
      !identity.rfReady ||
      report.pending ||
      report.identifying ||
      !["boot-locked", "disabled", "maintenance-locked"].includes(report.mode)
    )
      throw new Error(
        "Service mode is unavailable in the current controller state."
      )
    if (report.mode !== "maintenance-locked") {
      const response = await this.request(
        "maintenance enter",
        /maintenance request=enter accepted=[01][^\r\n]*\r?\n/
      )
      accepted(response, "maintenance request=enter ")
    }
    return this.refreshInternal()
  }

  async set(role: SocketRole, state: SocketState) {
    return this.exclusive(() => this.setInternal(role, state))
  }

  private async setInternal(role: SocketRole, state: SocketState) {
    const { identity, report } = await this.refreshInternal()
    if (
      !canControl(identity, report) ||
      !this.sockets.some((s) => s.role === role) ||
      (state !== "on" && state !== "off")
    )
      throw new Error("Control unavailable.")
    const response = await this.request(
      "socket set " + role + " " + state,
      /maintenance_raw device=[^\r\n]+\r?\n/
    )
    const v = accepted(response, "maintenance_raw ")
    if (v.device !== role || v.state !== state || v.queued_only !== "1")
      throw new Error("Command acknowledgement mismatch.")
    return this.refreshInternal()
  }

  async identify(role: SocketRole) {
    return this.exclusive(() => this.identifyInternal(role))
  }

  private async identifyInternal(role: SocketRole) {
    const { identity, report } = await this.refreshInternal()
    if (
      !canControl(identity, report) ||
      !this.sockets.some((s) => s.role === role)
    )
      throw new Error("Identification unavailable.")
    const response = await this.request(
      "socket identify " + role,
      /socket_identify_request device=[^\r\n]+\r?\n/
    )
    const v = accepted(response, "socket_identify_request ")
    if (v.device !== role || v.queued_only !== "1")
      throw new Error("Identification acknowledgement mismatch.")
    return this.refreshInternal()
  }

  async close() {
    this.closed = true
    this.fail(new Error("USB disconnected."))
    try {
      await this.reader?.cancel()
    } catch {
      /* disconnected */
    }
    try {
      await this.pump
    } catch {
      /* disconnected */
    }
    try {
      this.reader?.releaseLock()
    } catch {
      /* disconnected */
    }
    try {
      this.writer?.releaseLock()
    } catch {
      /* disconnected */
    }
    this.reader = null
    this.writer = null
    try {
      await this.port.close()
    } catch {
      /* disconnected */
    }
  }
}
