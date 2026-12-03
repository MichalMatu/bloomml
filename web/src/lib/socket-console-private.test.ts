import { describe, expect, it, vi } from "vitest"
import {
  encodePrivateWifiFrame,
  parseWifiStatus,
  PRIVATE_WIFI_FIRMWARE,
  SocketConsole,
  type SerialPortLike,
} from "./socket-console"

const status = (fw: string) =>
  "status firmware_sha=" +
  fw +
  " boot_id=1234abcd outputs=fake-locked rf_ready=0\r\n" +
  "maintenance mode=boot-locked status=0 enter_pending=0 exit_pending=0 rearm_pending=0 raw_pending=0 raw_result=0 raw_endpoint=65535 raw_state=0 tx_status=0 tx_error=0 physical_state=unknown\r\n" +
  "socket_identify active=0 endpoint=65535 completed=0 total=8 physical_state=unknown\r\n"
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
function fixture(fw = PRIVATE_WIFI_FIRMWARE, arm = true) {
  let receiver: ReadableStreamDefaultController<Uint8Array>
  const commands: string[] = []
  let frame: Uint8Array | undefined
  let privateArmed = false
  let queued = false
  const send = (s: string) => {
    const bytes = new TextEncoder().encode(s)
    for (let i = 0; i < bytes.length; i += 7)
      receiver.enqueue(bytes.slice(i, i + 7))
  }
  const port: SerialPortLike = {
    readable: new ReadableStream({
      start(c) {
        receiver = c
      },
    }),
    writable: new WritableStream({
      write(bytes) {
        if (privateArmed) {
          frame = bytes
          privateArmed = false
          expect(new TextDecoder().decode(bytes)).toBe(
            "4C6162 7465737431323334\n"
          )
          queued = true
          send("wifi provisioning queued\r\ngrowbox> ")
          return
        }
        const c = new TextDecoder().decode(bytes).trim()
        commands.push(c)
        if (c === "status") send(status(fw) + "growbox> ")
        else if (c === "rf list") send(registry + "growbox> ")
        else if (c === "wifi status")
          send(
            "wifi state=" +
              (queued ? "queued" : "idle") +
              " ready=0\r\ngrowbox> "
          )
        else if (c === "wifi provision") {
          privateArmed = arm
          send(
            arm
              ? "wifi private input ready; send one frame followed by LF\r\n"
              : "wifi provisioning unavailable\r\ngrowbox> "
          )
        }
      },
    }),
    open: vi.fn(async () => {}),
    close: vi.fn(async () => {}),
  }
  return { port, commands, frame: () => frame }
}
describe("private USB provisioning", () => {
  it("encodes exact bounded frames and rejects invalid input", () => {
    expect(
      new TextDecoder().decode(encodePrivateWifiFrame("Lab", "test1234"))
    ).toBe("4C6162 7465737431323334\n")
    expect(() => encodePrivateWifiFrame("", "test1234")).toThrow()
    expect(() => encodePrivateWifiFrame("Lab", "short")).toThrow()
    expect(() => encodePrivateWifiFrame("Lab", "test\n1234")).toThrow()
    expect(() => encodePrivateWifiFrame("a".repeat(33), "test1234")).toThrow()
    expect(() => parseWifiStatus("wifi state=idle ready=1")).toThrow()
  })
  it("waits for the private marker without a prompt, then wipes the sent frame", async () => {
    const f = fixture()
    const c = new SocketConsole(f.port)
    await c.connect()
    expect(await c.provisionWifi("Lab", "test1234")).toEqual({
      state: "queued",
      ready: false,
    })
    expect(f.commands).toEqual([
      "status",
      "rf list",
      "status",
      "wifi status",
      "wifi provision",
      "wifi status",
    ])
    expect(f.frame()?.every((b) => b === 0)).toBe(true)
    await c.close()
  })
  it("never sends secrets to an unqualified firmware", async () => {
    const f = fixture("abcdefabcdefabcdefabcdefabcdefabcdefabcd")
    const c = new SocketConsole(f.port)
    await c.connect()
    await expect(c.provisionWifi("Lab", "test1234")).rejects.toThrow(
      "unavailable"
    )
    expect(f.commands).toEqual(["status", "rf list", "status"])
    expect(f.frame()).toBeUndefined()
  })
  it("never sends secrets if the private ingress is unavailable", async () => {
    const f = fixture(PRIVATE_WIFI_FIRMWARE, false)
    const c = new SocketConsole(f.port)
    await c.connect()
    await expect(c.provisionWifi("Lab", "test1234")).rejects.toThrow("Restart")
    expect(f.frame()).toBeUndefined()
  })
})
