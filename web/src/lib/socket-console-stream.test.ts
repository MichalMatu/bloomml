import { describe, expect, it, vi } from "vitest"
import { SocketConsole, type SerialPortLike } from "./socket-console"

const fw = "abcdefabcdefabcdefabcdefabcdefabcdefabcd"
const status = (boot = "1234abcd", rf = 1) =>
  "status firmware_sha=" +
  fw +
  " boot_id=" +
  boot +
  " reset_reason=1 uptime_ms=1234 outputs=fake-locked rf_ready=" +
  rf +
  " internal_total=100 internal_free=20 hwm_semantics=min_free_since_create\r\n" +
  "maintenance mode=maintenance-locked status=0 enter_pending=0 exit_pending=0 rearm_pending=0 raw_pending=0 raw_result=1 raw_endpoint=1 raw_state=0 tx_status=1 tx_error=0 physical_state=unknown\r\n" +
  "socket_identify active=0 endpoint=1 completed=8 total=8 physical_state=unknown\r\n"
const registry = ["fan:1", "lamp:2", "humidifier:3"]
  .map((item) => {
    const [role, id] = item.split(":")
    return (
      "  " +
      role +
      " label=remote_socket_" +
      id +
      " on=1/0x1 off=2/0x2 bits=32 protocol=2 pulse_us=560 repeat=10 status=known\r\n"
    )
  })
  .join("")
const ack =
  "maintenance_raw device=fan state=on accepted=1 mode=maintenance-locked queued_only=1 physical_state=unknown\r\n"

function fakePort(respond: (command: string) => string | null) {
  let receiver: ReadableStreamDefaultController<Uint8Array>
  const commands: string[] = []
  const encoder = new TextEncoder()
  const send = (body: string) => {
    const bytes = encoder.encode(body)
    for (let i = 0; i < bytes.length; i += 7)
      receiver.enqueue(bytes.slice(i, i + 7))
  }
  const port: SerialPortLike = {
    readable: new ReadableStream({
      start(controller) {
        receiver = controller
      },
    }),
    writable: new WritableStream({
      write(bytes) {
        const command = new TextDecoder().decode(bytes).trim()
        commands.push(command)
        const body = respond(command)
        if (body !== null) send(command + "\r\n" + body + "growbox> ")
      },
    }),
    open: vi.fn(async () => {}),
    close: vi.fn(async () => {}),
  }
  return { port, commands, send, end: () => receiver.close() }
}

describe("socket console stream transactions", () => {
  it("accepts fragmented firmware-shaped replies and sends a single typed command", async () => {
    const fake = fakePort((c) =>
      c === "status" ? status() : c === "rf list" ? registry : ack
    )
    const client = new SocketConsole(fake.port)
    expect((await client.connect()).sockets).toHaveLength(3)
    const result = await client.set("fan", "on")
    expect(result.identity.bootId).toBe("1234abcd")
    expect(fake.commands).toEqual([
      "status",
      "rf list",
      "status",
      "socket set fan on",
      "status",
    ])
    await client.close()
    expect(fake.port.close).toHaveBeenCalled()
  })

  it("rejects overlapping whole operations without dispatching a second command", async () => {
    const fake = fakePort((c) =>
      c === "status" ? status() : c === "rf list" ? registry : ack
    )
    const client = new SocketConsole(fake.port)
    await client.connect()
    const first = client.set("fan", "on")
    await expect(client.identify("lamp")).rejects.toThrow("busy")
    await first
    expect(fake.commands.filter((c) => c.startsWith("socket "))).toEqual([
      "socket set fan on",
    ])
    await client.close()
  })

  it("closes on boot identity change before any write command", async () => {
    let calls = 0
    const fake = fakePort((c) =>
      c === "status"
        ? status(++calls === 1 ? "1234abcd" : "1234abce")
        : registry
    )
    const client = new SocketConsole(fake.port)
    await client.connect()
    await expect(client.set("fan", "on")).rejects.toThrow("restarted")
    await expect(client.refresh()).rejects.toThrow("unavailable")
    expect(fake.commands).toEqual(["status", "rf list", "status"])
    expect(fake.port.close).toHaveBeenCalled()
  })

  it("never retransmits an ambiguous physical acknowledgement", async () => {
    const fake = fakePort((c) =>
      c === "status"
        ? status()
        : c === "rf list"
          ? registry
          : ack.replace("device=fan", "device=lamp")
    )
    const client = new SocketConsole(fake.port)
    await client.connect()
    await expect(client.set("fan", "on")).rejects.toThrow("mismatch")
    await expect(client.set("fan", "on")).rejects.toThrow("unavailable")
    expect(fake.commands.filter((c) => c.startsWith("socket "))).toEqual([
      "socket set fan on",
    ])
  })

  it("rejects RF unavailable without physical dispatch", async () => {
    const fake = fakePort((c) =>
      c === "status" ? status("1234abcd", 0) : registry
    )
    const client = new SocketConsole(fake.port)
    await client.connect()
    await expect(client.identify("fan")).rejects.toThrow("unavailable")
    expect(fake.commands.every((c) => !c.startsWith("socket "))).toBe(true)
  })

  it("rejects disconnected stream and closes the session", async () => {
    let calls = 0
    const fake = fakePort((c) =>
      c === "status" ? (++calls === 1 ? status() : null) : registry
    )
    const client = new SocketConsole(fake.port)
    await client.connect()
    const refreshing = client.refresh()
    fake.end()
    await expect(refreshing).rejects.toThrow()
    expect(fake.port.close).toHaveBeenCalled()
  })
})
