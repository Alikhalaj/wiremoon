// Run with: node tests/model.test.js
const assert = require("assert")
const fs = require("fs")
const path = require("path")
const vm = require("vm")

const model = {}
vm.createContext(model)
vm.runInContext(fs.readFileSync(path.join(__dirname, "../Model.js"), "utf8"), model)
const plain = value => JSON.parse(JSON.stringify(value))
const parse = output => plain(model.parseTunnels(output))

const a = "a16f98f6-b50e-46b0-9028-3b909a5b3414"
const b = "b16f98f6-b50e-46b0-9028-3b909a5b3414"

assert.deepStrictEqual(parse(""), [])
assert.deepStrictEqual(
  parse(`${b}:wireguard:::Work\n${a}:wireguard:activated:wg0:home\n${a}:802-11-wireless:activated:wlan0:wifi\n`),
  [{ uuid: a, state: "up", device: "wg0", name: "home" }, { uuid: b, state: "down", device: "", name: "Work" }])

// Escaped separators, and markup kept as the literal text it is.
assert.strictEqual(parse(`${a}:wireguard:::a\\:b\\\\c`)[0].name, "a:b\\c")
assert.strictEqual(parse(`${a}:wireguard:::<img src="x">`)[0].name, '<img src="x">')

// Malformed input is dropped or bounded.
assert.deepStrictEqual(parse("--help:wireguard:::x"), [])
assert.strictEqual(parse(`${a}:wireguard:activated:../../etc:x`)[0].device, "")
assert.strictEqual(parse(`${a}:wireguard:activated:..:x`)[0].device, "")
assert.strictEqual(parse(`${a}:wireguard:::${"x".repeat(5000)}`)[0].name.length, 200)
assert.strictEqual(parse(`${a}:wireguard:::x\n`.repeat(500)).length, 64)

// Going on takes the active tunnel down first; going off touches no other.
const steps = (tunnels, on) => plain(model.switchCommands(tunnels, a, on)).map(c => c.slice(4).join(" "))
const other = state => [{ uuid: a, state: "down" }, { uuid: b, state }]
assert.deepStrictEqual(steps(other("up"), true), [`down uuid ${b}`, `up uuid ${a}`])
assert.deepStrictEqual(steps(other("starting"), true), [`down uuid ${b}`, `up uuid ${a}`])
assert.deepStrictEqual(steps(other("down"), true), [`up uuid ${a}`])
assert.deepStrictEqual(steps(other("up"), false), [`down uuid ${a}`])

const sample = (device, time, received, sent) => ({ device, time, received, sent })
assert.deepStrictEqual(plain(model.rates(sample("wg0", 0, 0, 100), sample("wg0", 2000, 4096, 100))), { received: 2048, sent: 0 })
assert.strictEqual(model.rates(null, sample("wg0", 0, 0, 0)), null)
assert.strictEqual(model.rates(sample("wg0", 0, 0, 0), sample("wg1", 1000, 9, 9)), null)
assert.strictEqual(model.rates(sample("wg0", 0, 500, 0), sample("wg0", 1000, 0, 0)).received, 0)
assert.deepStrictEqual(plain(model.scaled(672)), { value: 672, decimals: 0, unit: "B/s" })
assert.deepStrictEqual(plain(model.scaled(1536)), { value: 1.5, decimals: 1, unit: "KiB/s" })

// Every place that shows dynamic text must be plain text.
const qml = fs.readFileSync(path.join(__dirname, "../BarWidget.qml"), "utf8")
assert.strictEqual((qml.match(/\bText \{/g) || []).length, (qml.match(/textFormat: Text\.PlainText/g) || []).length)

// The translations carry the same keys.
const keys = code => Object.keys(JSON.parse(fs.readFileSync(path.join(__dirname, `../i18n/${code}.json`), "utf8")))
assert.deepStrictEqual(keys("da"), keys("en"))

console.log("ok")
