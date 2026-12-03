import { describe, expect, it, vi } from "vitest"
import {
  PRIVATE_WIFI_FIRMWARE,
  SocketConsole,
  type SerialPortLike,
} from "./socket-console"

const idle =
  "shelly state=idle available=0 relay=unknown power_available=0 power_w=0.000\r\n"
const waiting =
  "shelly state=channel available=0 relay=unknown power_available=0 power_w=0.000\r\n"
const complete =
  "shelly state=completed available=1 relay=on power_available=1 power_w=2.500\r\n"
function fixture(
  options: {
    offline?: boolean
    restart?: boolean
    ambiguous?: boolean
    unexpectedIdle?: boolean
    failed?: boolean
  } = {}
) {
  let receiver: ReadableStreamDefaultController<Uint8Array>
  const commands: string[] = []
  let dispatched = false
  let reads = 0
  const send = (s: string) => {
    const bytes = new TextEncoder().encode(s + "growbox> ")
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
        const command = new TextDecoder().decode(bytes).trim()
        commands.push(command)
        if (command === "status") {
          const boot = options.restart && dispatched ? "1234abcd" : "abcdef12"
          send(
            "status firmware_sha=" +
              PRIVATE_WIFI_FIRMWARE +
              " boot_id=" +
              boot +
              " outputs=fake-locked rf_ready=0\r\n" +
              "maintenance mode=boot-locked status=0 enter_pending=0 exit_pending=0 rearm_pending=0 raw_pending=0 raw_result=0 raw_endpoint=65535 raw_state=0 tx_status=0 tx_error=0 physical_state=unknown\r\n" +
              "socket_identify active=0 endpoint=65535 completed=0 total=8 physical_state=unknown\r\n"
          )
        } else if (command === "rf list") {
          send(
            ["fan:1", "lamp:2", "humidifier:3"]
              .map((x) => {
                const [role, id] = x.split(":")
                return (
                  "  " +
                  role +
                  " label=remote_socket_" +
                  id +
                  " on=1/0x1 off=2/0x2 bits=32 protocol=2 pulse_us=560 repeat=10 status=known\r\n"
                )
              })
              .join("")
          )
        } else if (command === "wifi status") {
          send(
            options.offline
              ? "wifi state=idle ready=0\r\n"
              : "wifi state=started ready=1\r\n"
          )
        } else if (command === "shelly status") {
          if (!dispatched || options.unexpectedIdle) send(idle)
          else if (options.failed)
            send(
              "shelly state=failed available=0 relay=unknown power_available=0 power_w=0.000\r\n"
            )
          else send(reads++ === 0 ? waiting : complete)
        } else if (command === "shelly probe C0A80A14 020203040506 4 3") {
          dispatched = true
          send(
            options.ambiguous
              ? "shelly probe accepted\r\nshelly probe rejected\r\n"
              : "shelly probe accepted\r\n"
          )
        } else throw new Error("Unexpected command")
      },
    }),
    open: vi.fn(async () => {}),
    close: vi.fn(async () => {}),
  }
  return { port, commands }
}
describe("one-shot read-only network probe stream", () => {
  const probe = (client: SocketConsole) =>
    client.probeShelly("192.168.10.20", "020203040506", 4, 3)
  it("polls until terminal result without replaying the probe", async () => {
    const f = fixture()
    const c = new SocketConsole(f.port)
    await c.connect()
    expect(await probe(c)).toEqual({
      state: "completed",
      available: true,
      relay: "on",
      power: 2.5,
    })
    expect(
      f.commands.filter((x) => x.startsWith("shelly probe "))
    ).toHaveLength(1)
    expect(f.commands.filter((x) => x === "shelly status")).toHaveLength(3)
    await c.close()
  })
  it("rejects offline before dispatch", async () => {
    const f = fixture({ offline: true })
    const c = new SocketConsole(f.port)
    await c.connect()
    await expect(probe(c)).rejects.toThrow("connected Wi-Fi")
    expect(f.commands.some((x) => x.startsWith("shelly probe "))).toBe(false)
  })
  it("rejects ambiguous acknowledgement, unexpected idle and restart without retry", async () => {
    for (const options of [
      { ambiguous: true },
      { unexpectedIdle: true },
      { restart: true },
    ]) {
      const f = fixture(options)
      const c = new SocketConsole(f.port)
      await c.connect()
      await expect(probe(c)).rejects.toThrow()
      expect(
        f.commands.filter((x) => x.startsWith("shelly probe "))
      ).toHaveLength(1)
      expect(f.port.close).toHaveBeenCalled()
    }
  })
  it("returns terminal failure without inventing relay state", async () => {
    const f = fixture({ failed: true })
    const c = new SocketConsole(f.port)
    await c.connect()
    expect(await probe(c)).toEqual({
      state: "failed",
      available: false,
      relay: "unknown",
      power: null,
    })
    expect(
      f.commands.filter((x) => x.startsWith("shelly probe "))
    ).toHaveLength(1)
    await c.close()
  })
})
