// Everything that needs no QML, so node can test it.

var MAX_TUNNELS = 64
var MAX_TEXT = 200
var STATES = { activated: "up", activating: "starting", deactivating: "stopping" }

// Splits a terse line on unescaped colons; nmcli writes ":" as "\:" and "\" as "\\".
function splitTerse(line) {
  var fields = []
  var field = ""
  for (var i = 0; i < line.length; i++) {
    if (line[i] === "\\" && i + 1 < line.length) field += line[++i]
    else if (line[i] === ":") { fields.push(field); field = "" }
    else field += line[i]
  }
  fields.push(field)
  return fields
}

// One line, no control characters, bounded length.
function clean(text) {
  return String(text || "").replace(/[\u0000-\u001f\u007f]+/g, " ").trim().slice(0, MAX_TEXT)
}

// The interface becomes part of a path under /sys, so it must be a plain name.
function interfaceName(text) {
  return /^[^\/\s]{1,15}$/.test(text) && text !== "." && text !== ".." ? text : ""
}

// Output of `nmcli -t -f UUID,TYPE,STATE,DEVICE,NAME connection show`.
function parseTunnels(output) {
  var tunnels = []
  var lines = String(output || "").split("\n")
  for (var i = 0; i < lines.length && tunnels.length < MAX_TUNNELS; i++) {
    var fields = splitTerse(lines[i])
    if (fields.length !== 5 || fields[1] !== "wireguard") continue
    if (!/^[0-9a-fA-F-]{36}$/.test(fields[0])) continue
    tunnels.push({
      uuid: fields[0],
      state: STATES[fields[2]] || "down",
      device: interfaceName(fields[3]),
      name: clean(fields[4])
    })
  }
  // By name, as in Wiremoon, so a row stays put when its tunnel is switched.
  tunnels.sort(function(a, b) { return a.name.toLowerCase().localeCompare(b.name.toLowerCase()) })
  return tunnels
}

// The nmcli runs that switch a tunnel. One at a time, as Wiremoon does: two
// tunnels that both want all traffic would fight over it.
function switchCommands(tunnels, uuid, on) {
  var base = ["nmcli", "--wait", "20", "connection"]
  if (!on) return [base.concat("down", "uuid", uuid)]
  var commands = []
  for (var i = 0; i < tunnels.length; i++) {
    var other = tunnels[i]
    if (other.uuid !== uuid && (other.state === "up" || other.state === "starting"))
      commands.push(base.concat("down", "uuid", other.uuid))
  }
  commands.push(base.concat("up", "uuid", uuid))
  return commands
}

// Bytes per second between two samples of { device, time (ms), received, sent }.
function rates(before, now) {
  var seconds = before && before.device === now.device ? (now.time - before.time) / 1000 : 0
  if (seconds <= 0) return null
  return {
    received: Math.max(0, now.received - before.received) / seconds,
    sent: Math.max(0, now.sent - before.sent) / seconds
  }
}

// A rate as a number and its unit: { value: 1.5, decimals: 1, unit: "KiB/s" }.
function scaled(bytesPerSecond) {
  var units = ["B/s", "KiB/s", "MiB/s", "GiB/s"]
  var value = bytesPerSecond
  var unit = 0
  while (value >= 1024 && unit < units.length - 1) { value /= 1024; unit++ }
  return { value: value, decimals: unit > 0 && value < 100 ? 1 : 0, unit: units[unit] }
}
