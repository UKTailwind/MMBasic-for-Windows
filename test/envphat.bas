' envphat.bas: a test of the Raspberry Pi's connector with Pimoroni's Enviro pHAT on it (it should do on a CMM2 too).
' Pins 3 and 5: I2C, with a BMP280 (77 hex), an LSM303D (1D), a TCS3472 (29) and an ADS1015 (49, or 48 on the first ones made). Pin 7: its two lamps.
' RUN "envphat.bas" tests it; RUN "envphat.bas", "live" shows its readings until a key is pressed.
Option Explicit
Option Default None
Const ACC = &h1D, COL = &h29, BMP = &h77
Dim integer b(63), w(63), c(11), adc, wrong, n, k, bad, gain, off, lit
Dim float tc, hpa, x, y, z, v(3), t
Dim string s

startup
s = scan$()
check "the four chips answer, and nothing else", s = "1D 29 48 77 " Or s = "1D 29 49 77 ", s
adc = Choice(Instr(s, "48"), &h48, &h49)
rd BMP, &hD0, 1
check "BMP280: its number", b(0) = &h58 Or b(0) = &h60, Hex$(b(0))
rd ACC, &h0F, 1
check "LSM303D: its number", b(0) = &h49, Hex$(b(0))
rd COL, &hB2, 1
check "TCS3472: its number", b(0) = &h44 Or b(0) = &h4D Or b(0) = &h10 Or b(0) = &h14, Hex$(b(0))
prepare
If MM.CMDLINE$ <> "" Then live

' six bytes written at once, and read back at once (the compass's offsets, which are 0 when it starts)
bad = 0
For n = 1 To 50
  For k = 1 To 6
    w(k) = (n * 37 + k * 91) And 255
  Next
  send ACC, &h96, 6
  rd ACC, &h96, 6
  For k = 1 To 6
    If b(k - 1) <> w(k) Then Inc bad
  Next
Next
For k = 1 To 6
  w(k) = 0
Next
send ACC, &h96, 6
Pause 60                       ' (the next magnetic reading is then made without them)
check "300 bytes written and read back", bad = 0, Str$(bad) + " wrong"

climate
check "BMP280: a room's temperature (C)", tc > 5 And tc < 60, Str$(tc, 0, 2)
check "BMP280: the air's pressure (hPa)", hpa > 850 And hpa < 1080, Str$(hpa, 0, 2)
xyz &hA8, 2 / 32768
t = Sqr(x * x + y * y + z * z)
check "LSM303D: the Earth pulls with 1 g", t > 0.85 And t < 1.15, Str$(t, 0, 3) + " g: " + three$()
xyz &h88, 2 / 32768
t = Sqr(x * x + y * y + z * z)
check "LSM303D: a magnetic field (gauss)", t > 0.1 And t < 2, Str$(t, 0, 3) + ": " + three$()

' the lamps, by pin 7, seen by the light sensor
gain = 3
Do While light() > 30000 And gain > 0
  Inc gain, -1
  wr COL, &h8F, gain
  Pause 400
Loop
bad = 0
s = ""
For n = 1 To 3
  lamp 0
  off = light()
  lamp 1
  lit = light()
  If lit < off * 1.03 + 10 Then Inc bad
  s = s + Str$(off) + "/" + Str$(lit) + " "
Next
lamp 0
check "pin 7: the sensor sees the lamps (off/on)", bad = 0, s + "(if not: hold white paper over the board)"
volts
check "ADS1015: its four inputs", v(0) > -0.1 And v(1) > -0.1 And v(2) > -0.1 And v(3) > -0.1, four$()

probe &h50
check "nothing at address 50: an error, no wait", MM.I2C <> 0, Str$(MM.I2C)
t = Timer
For n = 1 To 200
  rd ACC, &hA8, 6
Next
t = (Timer - t) * 5
Print "a register written and six bytes read: " + Str$(t, 0, 0) + " us"
finish
Print Str$(wrong) + " wrong"
End

Sub check(what As string, good As integer, got As string)
  Print what + Space$(46 - Len(what)) + Choice(good, "ok     ", "WRONG  ") + got
  If Not good Then Inc wrong
End Sub

Sub wr(a As integer, r As integer, v1 As integer)
  w(1) = v1
  send a, r, 1
End Sub

' ---- the board itself
Sub startup
  SetPin 7, DOUT
  lamp 0
  I2C Open 400, 1000
End Sub
Sub finish
  I2C Close
  SetPin 7, Off
End Sub
Sub lamp(on1 As integer)
  Pin(7) = on1
End Sub
Sub probe(a As integer)
  I2C Check a
End Sub
Sub send(a As integer, r As integer, m As integer)
  w(0) = r
  I2C Write a, 0, m + 1, w()
  If MM.I2C Then Error "I2C: no answer from " + Hex$(a)
End Sub
Sub rd(a As integer, r As integer, m As integer)
  I2C Write a, 1, 1, r
  I2C Read a, 0, m, b()
  If MM.I2C Then Error "I2C: no answer from " + Hex$(a)
End Sub
' ---- to here

Function scan$()
  Local integer a
  For a = 8 To &h77
    probe a
    If MM.I2C = 0 Then scan$ = scan$ + Hex$(a, 2) + " "
  Next
End Function

Function word(at As integer, signed As integer) As integer
  word = b(at) + 256 * b(at + 1)
  If signed And word > 32767 Then Inc word, -65536
End Function

Sub prepare
  Local integer i
  wr BMP, &hE0, &hB6
  Pause 50
  rd BMP, &h88, 24
  For i = 0 To 11
    c(i) = word(i * 2, i <> 0 And i <> 3)
  Next
  wr BMP, &hF5, 0
  wr BMP, &hF4, &hB7
  wr ACC, &h20, &h57
  wr ACC, &h21, &hC0
  wr ACC, &h24, &h90
  wr ACC, &h25, 0
  wr ACC, &h26, 0
  wr COL, &h80, 1
  Pause 5
  wr COL, &h81, &hC0
  wr COL, &h8F, 3
  wr COL, &h80, 3
  Pause 400
End Sub

Sub climate
  Local float v1, v2, p, f
  Local integer rt, rp
  rd BMP, &hF7, 6
  rp = b(0) * 4096 + b(1) * 16 + b(2) \ 16
  rt = b(3) * 4096 + b(4) * 16 + b(5) \ 16
  v1 = (rt / 16384 - c(0) / 1024) * c(1)
  v2 = (rt / 131072 - c(0) / 8192) ^ 2 * c(2)
  f = v1 + v2
  tc = f / 5120
  v1 = f / 2 - 64000
  v2 = v1 * v1 * c(8) / 32768 + v1 * c(7) * 2
  v2 = v2 / 4 + c(6) * 65536
  v1 = (c(5) * v1 * v1 / 524288 + c(4) * v1) / 524288
  v1 = (1 + v1 / 32768) * c(3)
  p = (1048576 - rp - v2 / 4096) * 6250 / v1
  hpa = (p + (c(11) * p * p / 2147483648 + p * c(10) / 32768 + c(9)) / 16) / 100
End Sub

Sub xyz(r As integer, unit As float)
  rd ACC, r, 6
  x = word(0, 1) * unit
  y = word(2, 1) * unit
  z = word(4, 1) * unit
End Sub

Function three$()
  three$ = Str$(x, 0, 3) + ", " + Str$(y, 0, 3) + ", " + Str$(z, 0, 3)
End Function

Function light() As integer
  Pause 330
  rd COL, &hB4, 8
  light = word(0, 0)
End Function

Sub volts
  Local integer i, r
  For i = 0 To 3
    w(1) = &hC1 + i * 16 + Choice(adc = &h48, 2, 0)
    w(2) = &h83
    send adc, 1, 2
    Pause 3
    rd adc, 0, 2
    r = b(0) * 16 + b(1) \ 16
    If r > 2047 Then Inc r, -4096
    v(i) = r * Choice(adc = &h48, 4.096, 6.144) / 2048
  Next
End Sub

Function four$()
  Local integer i
  For i = 0 To 3
    four$ = four$ + Str$(v(i), 0, 2) + " V  "
  Next
End Function

Sub live
  Do While Inkey$ = ""
    climate
    Print Str$(tc, 0, 1) + " C  " + Str$(hpa, 0, 1) + " hPa  light " + Str$(light());
    xyz &hA8, 2 / 32768
    Print "  g " + three$();
    volts
    Print "  " + four$()
  Loop
  finish
  End
End Sub
