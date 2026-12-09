--[[
  MeshCore home screen on the RadioMaster GX12 (EdgeTX, 128x64).

  The name is mesh.lua because EdgeTX lists at most 6 characters.
  Layout follows the companion OLED home screen. Live fields come only
  from a passthrough status line, so 1RSS, RQly, and flight mode stay
  with the aircraft's ExpressLRS module.

  The line is: KD2PBU WIFI OK RSSI -- SNR --
  FREQ, BW, and TX are the firmware lock. Do not call getValue. Do not
  wrap background() or run() in pcall.
]]

local CALL = "KD2PBU"
local FREQ = "FREQ: 916.000 SF7"
local BW = "BW: 62.50 CR: 5"
local TX = "TX-17"

local wifi = nil
local rssi = nil
local snr = nil
local linkAt = -100000

local function now()
  return getTime()
end

local function lineFrom(data)
  if type(data) ~= "table" then return "" end
  local s = ""
  local n = #data
  for i = 3, n do
    local b = data[i]
    if type(b) ~= "number" or b == 0 or b < 32 or b > 126 then break end
    s = s .. string.char(b)
    if #s >= 40 then break end
  end
  return s
end

local function apply(line)
  if string.sub(line, 1, 7) ~= "KD2PBU " then return end
  linkAt = now()
  local w = string.match(line, "WIFI (%u+)")
  if w == "OK" or w == "LOST" then wifi = "WIFI " .. w end
  if string.match(line, "RSSI %-%-") then
    rssi = nil
    snr = nil
    return
  end
  local r = string.match(line, "RSSI ([%-]?%d+)")
  local s = string.match(line, "SNR ([%-]?%d+)")
  if r then rssi = tonumber(r) end
  if s then snr = tonumber(s) end
end

local function crsf()
  if not crossfireTelemetryPop then return end
  for _ = 1, 12 do
    local cmd, data = crossfireTelemetryPop()
    if cmd == nil then break end
    if (cmd == 0x80 or cmd == 0x7F) and type(data) == "table" and data[1] == 0xF1 then
      apply(lineFrom(data))
    end
  end
end

local function fresh()
  return (now() - linkAt) < 800
end

local function wifiLine()
  if not fresh() then return "NO TELEM" end
  if wifi then return wifi end
  return "WIFI --"
end

local function rssiParts()
  if not fresh() or type(rssi) ~= "number" or rssi == 0 then
    return "RSSI --", "SNR --"
  end
  local sn = "SNR --"
  if type(snr) == "number" then sn = string.format("SNR %d", snr) end
  return string.format("RSSI %d", rssi), sn
end

local function draw()
  local W = LCD_W or 128
  lcd.drawText(0, 0, CALL, 0)
  lcd.drawText(W, 0, TX, RIGHT or 0)
  lcd.drawText(0, 12, FREQ, 0)
  lcd.drawText(0, 24, BW, 0)
  local w = wifiLine()
  local flags = 0
  if w == "NO TELEM" or w == "WIFI LOST" then flags = INVERS or 0 end
  lcd.drawText(0, 40, w, flags)
  local a, b = rssiParts()
  lcd.drawText(0, 52, a, 0)
  lcd.drawText(W, 52, b, RIGHT or 0)
end

local function init() end

local function background()
  crsf()
end

local function run(event)
  lcd.clear()
  crsf()
  draw()
  return 0
end

return { init = init, background = background, run = run }
