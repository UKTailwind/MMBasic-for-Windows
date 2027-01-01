' enviro_phat.bas: live readings from Pimoroni's Enviro pHAT
'
' An example of using the I/O pins of a Raspberry Pi 4 or 5 in MMBasic. It shows how to
'   - find chips on the I2C bus, set them up and read them
'   - switch something on and off with a pin
'   - draw changing values on the screen without flicker
'
' The board goes straight on the Pi's 40-pin connector: fit it with the power off.
' Nothing has to be switched on in Linux. The pins have the CMM2's numbers, which are
' also their places on the connector:
'   pin 3    I2C data       } the four chips below
'   pin 5    I2C clock      }
'   pin 7    the two white lamps beside the light sensor: 1 is on
'
' Keys: L lamps on or off, C set the compass again, Q quit

Option Explicit
Option Default None

' ---- the chips' addresses on the I2C bus
Const WEATHER = &h77          ' BMP280: temperature and air pressure
Const COLOUR = &h29           ' TCS3472: light, and how much of it is red, green and blue
Const MOTION = &h1D           ' LSM303D: acceleration and magnetic field
Const LAMPS = 7               ' not a chip: the lamps' pin

Const SOFT = RGB(140, 155, 185)               ' the colour of the less important words

' ---- what has been read last
Dim float temperature, pressure                 ' degrees C, hPa
Dim float lightLevel                            ' 1 is very dark, 10000 is very bright
Dim integer red, green, blue                    ' 0 to 255, the brightest of them 255
Dim float ax, ay, az                            ' acceleration, in g
Dim float mx, my                                ' magnetic field along the board, in gauss
Dim float volts(3)                              ' the four analogue inputs

' ---- what the chips need from one reading to the next
Dim integer buf(31)                             ' the bytes that came from a chip
Dim float digT(3), digP(9)                      ' the BMP280's own corrections, made in its factory
Dim integer gain = 2                            ' the light sensor's: 0 to 3 for 1, 4, 16 or 60 times
Dim float times(3) = (1, 4, 16, 60)
Dim integer adc                                 ' the ADS1015's address: early boards have another
Dim float fullScale                             ' and its range in volts
Dim float mxLow, mxHigh, myLow, myHigh          ' the compass: the least and the most seen so far

' ---- the graph: a reading every five seconds, 360 of them are half an hour
Const POINTS = 360
Dim float tempWas(POINTS - 1), pressWas(POINTS - 1)
Dim integer kept, nextPoint = Timer

Dim integer lampsOn, finished
Dim string key

' ==== the program ====

Mode 1, 16                                      ' 800 x 600 in 65536 colours
SetPin LAMPS, DOUT                              ' the pin is an output from now on
Pin(LAMPS) = 0
I2C Open 400, 1000                              ' 400 kHz; a chip has 1000 ms to answer
FindChips
StartWeather
StartLight
StartMotion
ForgetCompass

Do
  ReadWeather
  ReadLight
  ReadMotion
  ReadVolts
  KeepForGraph

  Page Write 1                                  ' draw on page 1, which is not seen,
  DrawAll
  Page Copy 1 To 0, B                           ' then show it all at once: no flicker

  key = UCase$(Inkey$)
  Select Case key
    Case "L"
      lampsOn = Not lampsOn
      Pin(LAMPS) = lampsOn
    Case "C"
      ForgetCompass
    Case "Q", Chr$(27)
      finished = 1
  End Select
  Pause 50
Loop Until finished

Pin(LAMPS) = 0
SetPin LAMPS, Off                               ' give the pins back
I2C Close
Page Write 0
End

' ==== I2C ====

' Most chips work like these: each has numbered registers of a byte. To set one, send its
' number and the new value.
Sub WriteReg(chip As integer, reg As integer, value As integer)
  I2C Write chip, 0, 2, reg, value
  If MM.I2C <> 0 Then Error "No answer from the chip at address " + Hex$(chip)
End Sub

' To read, send the number of the first register, and then ask for as many bytes as are
' wanted. The 1 after the address keeps the bus for the read that follows at once.
Sub ReadRegs(chip As integer, reg As integer, count As integer)
  I2C Write chip, 1, 1, reg
  I2C Read chip, 0, count, buf()
  If MM.I2C <> 0 Then Error "No answer from the chip at address " + Hex$(chip)
End Sub

' Two bytes of buf() as a number, the low one first
Function Unsigned(at As integer) As integer
  Unsigned = buf(at) + 256 * buf(at + 1)
End Function

' The same for a number that can be below 0
Function Signed(at As integer) As integer
  Signed = Unsigned(at)
  If Signed > 32767 Then Inc Signed, -65536
End Function

Function Answers(chip As integer) As integer
  I2C Check chip
  Answers = (MM.I2C = 0)
End Function

Sub FindChips
  adc = &h49
  fullScale = 6.144
  If Not Answers(adc) Then                      ' the first boards made: inputs for 3.3 V only
    adc = &h48
    fullScale = 4.096
  EndIf
  If Answers(WEATHER) And Answers(COLOUR) And Answers(MOTION) And Answers(adc) Then Exit Sub
  Print "The Enviro pHAT does not answer. Is it pressed fully on to the connector?"
  Print "On the I2C bus there is:"
  Local integer chip, n
  For chip = 8 To 119
    If Answers(chip) Then
      Print "  address "; Hex$(chip, 2)
      Inc n
    EndIf
  Next
  If n = 0 Then Print "  nothing"
  End
End Sub

' ==== the weather: BMP280 ====

Sub StartWeather
  Local integer i
  WriteReg WEATHER, &hE0, &hB6                  ' reset
  Pause 50
  ReadRegs WEATHER, &h88, 24                    ' its twelve corrections
  digT(1) = Unsigned(0)
  digT(2) = Signed(2)
  digT(3) = Signed(4)
  digP(1) = Unsigned(6)
  For i = 2 To 9
    digP(i) = Signed(4 + 2 * i)
  Next
  WriteReg WEATHER, &hF5, &h08                  ' smooth the readings a little
  WriteReg WEATHER, &hF4, &hB7                  ' measure all the time, as finely as it can
  Pause 100
End Sub

' The sums are those of the chip's data sheet
Sub ReadWeather
  Local float rawT, rawP, a, b, fine, p
  ReadRegs WEATHER, &hF7, 6
  rawP = buf(0) * 4096 + buf(1) * 16 + buf(2) \ 16
  rawT = buf(3) * 4096 + buf(4) * 16 + buf(5) \ 16
  a = (rawT / 16384 - digT(1) / 1024) * digT(2)
  b = (rawT / 131072 - digT(1) / 8192) ^ 2 * digT(3)
  fine = a + b
  temperature = fine / 5120                     ' (a few degrees too high: the Pi below is warm)
  a = fine / 2 - 64000
  b = a * a * digP(6) / 32768 + a * digP(5) * 2
  b = b / 4 + digP(4) * 65536
  a = (digP(3) * a * a / 524288 + digP(2) * a) / 524288
  a = (1 + a / 32768) * digP(1)
  p = (1048576 - rawP - b / 4096) * 6250 / a
  a = digP(9) * p * p / 2147483648
  b = p * digP(8) / 32768
  pressure = (p + (a + b + digP(7)) / 16) / 100
End Sub

' ==== light: TCS3472 ====

' This chip wants 80 hex added to a register's number, and A0 to read several in a row
Sub StartLight
  WriteReg COLOUR, &h80, 1                      ' switch it on
  Pause 5
  WriteReg COLOUR, &h81, &hC0                   ' gather light for 154 ms each time
  WriteReg COLOUR, &h8F, gain
  WriteReg COLOUR, &h80, 3                      ' and start
  Pause 320
End Sub

Sub ReadLight
  Local integer all, r, g, b, most, was = gain
  ReadRegs COLOUR, &hB4, 8                      ' all the light, then its red, green and blue
  all = Unsigned(0)
  r = Unsigned(2)
  g = Unsigned(4)
  b = Unsigned(6)
  lightLevel = all / times(gain)
  most = Max(r, g, b, 1)
  red = 255 * r / most
  green = 255 * g / most
  blue = 255 * b / most
  If all > 50000 And gain > 0 Then Inc gain, -1    ' too bright for it, or too dark
  If all < 2000 And gain < 3 Then Inc gain
  If gain <> was Then
    WriteReg COLOUR, &h8F, gain
    Pause 320                                   ' (the next reading is then all at the new one)
  EndIf
End Sub

' ==== motion: LSM303D ====

Sub StartMotion
  WriteReg MOTION, &h20, &h57                   ' acceleration 50 times a second, all three ways
  WriteReg MOTION, &h21, &hC0                   ' up to 2 g
  WriteReg MOTION, &h24, &h90                   ' the magnetic field 50 times a second too
  WriteReg MOTION, &h25, 0                      ' up to 2 gauss
  WriteReg MOTION, &h26, 0                      ' all the time
  Pause 50
End Sub

' This one wants 80 hex added to read several registers in a row
Sub ReadMotion
  ReadRegs MOTION, &hA8, 6
  ax = Signed(0) * 2 / 32768
  ay = Signed(2) * 2 / 32768
  az = Signed(4) * 2 / 32768
  ReadRegs MOTION, &h88, 6
  mx = Signed(0) * 2 / 32768
  my = Signed(2) * 2 / 32768
  mxLow = Min(mxLow, mx)
  mxHigh = Max(mxHigh, mx)
  myLow = Min(myLow, my)
  myHigh = Max(myHigh, my)
End Sub

' The metal of the Pi and the chip's own error add something to the Earth's field. That turns
' with the board, and the Earth's does not. So once the board has been turned right round, the
' middle between the least and the most seen is what has to be taken away.
Sub ForgetCompass
  mxLow = 99
  myLow = 99
  mxHigh = -99
  myHigh = -99
End Sub

Function CompassReady() As integer
  CompassReady = (mxHigh - mxLow > 0.15 And myHigh - myLow > 0.15)
End Function

' ==== the analogue inputs: ADS1015 ====

Sub ReadVolts
  Local integer i, n
  For i = 0 To 3
    ' measure input i once: two bytes for register 1, the high one first
    I2C Write adc, 0, 3, 1, &hC1 + 16 * i + Choice(fullScale < 5, 2, 0), &h83
    Pause 2
    ReadRegs adc, 0, 2
    n = buf(0) * 16 + buf(1) \ 16               ' 12 bits
    If n > 2047 Then Inc n, -4096
    volts(i) = n * fullScale / 2048
  Next
End Sub

' ==== the screen ====

Sub KeepForGraph
  Local integer i
  If Timer < nextPoint Then Exit Sub
  nextPoint = Timer + 5000
  If kept = POINTS Then
    For i = 1 To POINTS - 1
      tempWas(i - 1) = tempWas(i)
      pressWas(i - 1) = pressWas(i)
    Next
    Inc kept, -1
  EndIf
  tempWas(kept) = temperature
  pressWas(kept) = pressure
  Inc kept
End Sub

Sub DrawAll
  CLS RGB(10, 16, 32)
  Text 12, 14, "Enviro pHAT", "LT", 3, 1, RGB(white), -1
  Text 788, 20, Time$, "RT", 2, 1, SOFT, -1
  DrawWeather 10, 56
  DrawLight 405, 56
  DrawMotion 10, 318
  DrawVolts 405, 318
  Text 400, 582, "L  lamps on or off      C  set the compass again      Q  quit", "CT", 1, 1, SOFT, -1
End Sub

Sub Panel(x As integer, y As integer, title As string)
  RBox x, y, 385, 252, 10, RGB(50, 70, 110), RGB(20, 28, 50)
  Text x + 14, y + 10, title, "LT", 2, 1, RGB(120, 170, 255), -1
End Sub

Sub DrawWeather(x As integer, y As integer)
  Panel x, y, "Weather"
  Text x + 14, y + 42, Str$(temperature, 0, 1) + " C", "LT", 3, 1, RGB(255, 190, 70), -1
  Text x + 371, y + 42, Str$(pressure, 0, 1) + " hPa", "RT", 3, 1, RGB(90, 220, 255), -1
  Graph x + 12, y + 80, tempWas(), 1, "C", RGB(255, 190, 70)
  Graph x + 12, y + 166, pressWas(), 1, "hPa", RGB(90, 220, 255)
End Sub

' One line of the graph, as high as its own least and most, but never less than span
Sub Graph(x As integer, y As integer, was() As float, span As float, unit As string, c As integer)
  Local float low = was(0), high = was(0), middle
  Local integer i, y1, y2
  Box x, y, POINTS + 1, 76, 1, RGB(40, 54, 90), RGB(14, 20, 38)
  For i = 1 To kept - 1
    low = Min(low, was(i))
    high = Max(high, was(i))
  Next
  middle = (low + high) / 2
  low = Min(low, middle - span / 2)
  high = Max(high, middle + span / 2)
  For i = 0 To kept - 1
    y2 = y + 70 - 64 * (was(i) - low) / (high - low)
    If i = 0 Then y1 = y2
    Line x + Max(i - 1, 0), y1, x + i, y2, 1, c
    y1 = y2
  Next
  Text x + POINTS - 4, y + 4, Str$(high, 0, 1) + " " + unit, "RT", 7, 1, SOFT, -1
  Text x + POINTS - 4, y + 72, Str$(low, 0, 1) + " " + unit, "RB", 7, 1, SOFT, -1
End Sub

Sub DrawLight(x As integer, y As integer)
  Panel x, y, "Light"
  Text x + 371, y + 12, "lamps " + Choice(lampsOn, "on", "off"), "RT", 1, 1, Choice(lampsOn, RGB(white), SOFT), -1
  RBox x + 14, y + 46, 120, 120, 8, SOFT, RGB(red, green, blue)
  Text x + 74, y + 172, "its colour", "CT", 1, 1, SOFT, -1
  Bar x + 150, y + 50, 221, red / 255, RGB(230, 60, 60)
  Bar x + 150, y + 92, 221, green / 255, RGB(60, 200, 80)
  Bar x + 150, y + 134, 221, blue / 255, RGB(70, 120, 255)
  Text x + 14, y + 200, "how bright", "LT", 1, 1, SOFT, -1
  Text x + 371, y + 200, Str$(lightLevel, 0, 0), "RT", 1, 1, RGB(white), -1
  Bar x + 14, y + 218, 357, Log(Max(lightLevel, 1)) / Log(65535), RGB(255, 240, 180)
End Sub

' A bar filled from the left: part is 0 to 1
Sub Bar(x As integer, y As integer, w As integer, part As float, c As integer)
  Local integer n = (w - 4) * Min(Max(part, 0), 1)
  Box x, y, w, 20, 1, RGB(60, 80, 120), RGB(14, 20, 38)
  If n > 0 Then Box x + 2, y + 2, n, 16, 1, c, c
End Sub

Sub DrawMotion(x As integer, y As integer)
  Local integer cx = x + 100, cy = y + 128, r = 78
  Local float long1, a
  Panel x, y, "Motion"

  ' a spirit level: the bubble goes to the side that is higher
  Circle cx, cy, r, 2, 1, RGB(60, 80, 120), RGB(14, 20, 38)
  Circle cx, cy, 18, 1, 1, RGB(60, 80, 120)
  Line cx - r, cy, cx + r, cy, 1, RGB(40, 54, 90)
  Line cx, cy - r, cx, cy + r, 1, RGB(40, 54, 90)
  long1 = Max(Sqr(ax * ax + ay * ay), 1)
  Circle cx + 64 * ax / long1, cy - 64 * ay / long1, 11, 1, 1, RGB(white), RGB(120, 230, 120)
  Text cx, y + 218, Str$(ax, 2, 2) + " " + Str$(ay, 2, 2) + " " + Str$(az, 2, 2) + " g", "CT", 1, 1, RGB(white), -1

  ' a compass: the red end of the needle points north
  cx = x + 285
  Circle cx, cy, r, 2, 1, RGB(60, 80, 120), RGB(14, 20, 38)
  If CompassReady() Then
    a = Atan2(mx - (mxLow + mxHigh) / 2, my - (myLow + myHigh) / 2)
    Needle cx, cy, a, RGB(240, 70, 70)
    Needle cx, cy, a + Pi, RGB(200, 200, 210)
    Circle cx, cy, 5, 1, 1, RGB(white), RGB(black)
    Text cx, y + 218, Str$((Deg(-a) + 360) Mod 360) + " degrees", "CT", 1, 1, RGB(white), -1
  Else
    Text cx, cy - 8, "turn the Pi", "CM", 1, 1, SOFT, -1
    Text cx, cy + 8, "right round once", "CM", 1, 1, SOFT, -1
  EndIf
End Sub

Sub Needle(cx As integer, cy As integer, a As float, c As integer)
  Local integer tx = cx + 66 * Sin(a), ty = cy - 66 * Cos(a)
  Local integer sx = 8 * Cos(a), sy = 8 * Sin(a)
  Triangle tx, ty, cx - sx, cy - sy, cx + sx, cy + sy, c, c
End Sub

Sub DrawVolts(x As integer, y As integer)
  Local integer i
  Panel x, y, "Analogue inputs"
  For i = 0 To 3
    Text x + 14, y + 50 + i * 42, "A" + Str$(i), "LT", 2, 1, SOFT, -1
    Bar x + 50, y + 50 + i * 42, 220, volts(i) / Choice(fullScale < 5, 3.3, 5), RGB(200, 120, 255)
    Text x + 371, y + 50 + i * 42, Str$(volts(i), 0, 2) + " V", "RT", 2, 1, RGB(white), -1
  Next
  Text x + 14, y + 224, "with nothing connected to them they drift", "LT", 1, 1, SOFT, -1
End Sub
