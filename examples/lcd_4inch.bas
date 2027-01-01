' lcd_4inch.bas: paint with a pen on Waveshare's 4inch RPi LCD (A), a display with touch
'
' An example of using SPI on a Raspberry Pi in MMBasic. It shows how to
'   - start a display that has the ILI9486 chip, and send it a picture or a part of one
'   - read its touch chip (XPT2046), which is on the same SPI but has to be read slowly
'   - turn what the touch chip says into places on the display, with three crosses to press
'
' The display goes on the first 26 pins of the Pi's connector: fit it with the power off.
' It uses these pins (the CMM2's numbers, which are also their places on the connector):
'   pin 19   SPI data to the display and the touch chip
'   pin 21   SPI data from the touch chip
'   pin 23   SPI clock
'   pin 18   says whether a command or data is coming     pin 24   selects the display
'   pin 22   resets the display                           pin 26   selects the touch chip
'                                                         pin 11   is low while it is touched
'
' It works as it is, but slowly: 9 seconds for a whole picture. Switch on Linux's own SPI for
' 50 times that speed. Type this in a terminal, once, and restart the Pi (it sets up the
' rest of the connector for MMBasic too):
'   sudo ~/mmbasic/install
'
' The picture is drawn in this window with MMBasic's ordinary commands, and LcdShow copies any
' part of it to the display. For a program of your own take everything from "the touch chip" on.
'
' Keys: C press the crosses again, Q quit

Option Explicit
Option Default None

' ---- the pins
Const DC = 18, RESET = 22, DISPLAY = 24, TOUCH = 26, TOUCHED = 11

' ---- the display
Const W = 480, H = 320
Const LCDSPEED = 16000000                       ' ours was also right at 32000000
Const TOUCHSPEED = 125000                       ' the touch chip is not reliable much faster
Const WAYUP = &h28                              ' &hE8 turns the picture upside down
Dim integer dots(W - 1)                         ' a line of the picture on its way to the display

' ---- from the touch chip's numbers to places: x = ax * u + bx * v + cx, and y the same way
Dim float ax, bx, cx, ay, by, cy
Dim string saved = MM.Info$(PATH) + "lcd_4inch.cal"     ' where they are kept for the next time

' ---- the paint program
Const TITLE = 24, BAR = 280, CELL = 36          ' the title's height, where the bar starts, a box's width
Dim integer colours(7)
Dim integer sizes(2) = (1, 4, 9)                ' the pens' radius
Dim integer colour = 1, pen = 1
Dim integer x, y, lastX = -1, lastY, down, good
Dim float took
Dim string key, clock

' ==== the program ====

Mode 4, 16                                      ' 480 x 432 in 65536 colours
For x = 0 To 7
  Read colours(x)
Next
Data RGB(white), RGB(yellow), RGB(red), RGB(magenta), RGB(blue), RGB(cyan), RGB(green), RGB(black)

LcdOpen
If Not TouchThere() Then
  Print "There is no answer from the touch chip: is the display on the pins?"
  End
EndIf
If Dir$(saved, FILE) = "" Then
  PressCrosses
Else
  Open saved For Input As #1
  Input #1, ax, bx, cx
  Input #1, ay, by, cy
  Close #1
EndIf

NewSheet
took = Timer
LcdShow 0, 0, W, H
took = Timer - took
Instructions

Do
  If TouchAt(x, y) Then
    If y < BAR Then
      Paint x, Max(y, TITLE + sizes(pen) + 1)
      down = 1
    Else
      lastX = -1
      If Not down Then                          ' a touch in the bar counts when the pen leaves it,
        down = 1                                ' with the last place: the first ones are less exact
        Do While Pin(TOUCHED) = 0
          good = TouchAt(x, y)
        Loop
        Choose x
      EndIf
    EndIf
  Else
    down = 0
    lastX = -1
    Pause 5
  EndIf

  If Time$ <> clock Then ShowClock
  key = UCase$(Inkey$)
  If key = "C" Then
    PressCrosses
    NewSheet
    LcdShow 0, 0, W, H
    Instructions
  EndIf
Loop Until key = "Q"

Box 0, 0, W, H, 0, , RGB(black)
LcdShow 0, 0, W, H                              ' leave the display dark
LcdClose
End

' ---- an empty sheet with its title and its bar
Sub NewSheet
  Box 0, 0, W, H, 0, , RGB(black)
  Text 4, 4, "MMBasic paint", LT, 4, 1, RGB(yellow)
  Line 0, TITLE - 1, W - 1, TITLE - 1, 1, RGB(gray)
  DrawBar
  clock = ""
  lastX = -1
End Sub

Sub DrawBar
  Local integer i, left
  Box 0, BAR, W, H - BAR, 0, , RGB(48, 48, 56)
  For i = 0 To 7
    left = i * CELL
    Box left + 3, BAR + 5, CELL - 6, 30, 1, RGB(gray), colours(i)
    If i = colour Then Box left + 1, BAR + 3, CELL - 2, 34, 2, RGB(white)
  Next
  For i = 0 To 2
    left = (8 + i) * CELL
    Circle left + CELL \ 2, BAR + 20, sizes(i), 0, 1, , RGB(white)
    If i = pen Then Box left + 1, BAR + 3, CELL - 2, 34, 2, RGB(white)
  Next
  Text (11 * CELL + W) \ 2, BAR + 20, "CLEAR", CM, 4, 1, RGB(white), RGB(48, 48, 56)
End Sub

Sub Choose(where As integer)
  Local integer n = where \ CELL
  If n > 10 Then                                ' CLEAR
    Box 0, TITLE, W, BAR - TITLE, 0, , RGB(black)
    LcdShow 0, TITLE, W, BAR - TITLE
  Else
    If n < 8 Then colour = n Else pen = n - 8
    DrawBar
    LcdShow 0, BAR, W, H - BAR
  EndIf
End Sub

' ---- from the last place to this one, as a row of filled circles
Sub Paint(toX As integer, toY As integer)
  Local integer r = sizes(pen), i, n, px, py
  toY = Min(toY, BAR - r - 2)
  If lastX < 0 Then
    lastX = toX
    lastY = toY
  EndIf
  n = Max(1, Max(Abs(toX - lastX), Abs(toY - lastY)) \ Max(1, r \ 2))
  For i = 0 To n
    Circle lastX + (toX - lastX) * i \ n, lastY + (toY - lastY) * i \ n, r, 0, 1, , colours(colour)
  Next
  px = Min(toX, lastX) - r - 1
  py = Min(toY, lastY) - r - 1
  LcdShow px, py, Abs(toX - lastX) + 2 * r + 3, Abs(toY - lastY) + 2 * r + 3
  lastX = toX
  lastY = toY
End Sub

Sub ShowClock
  clock = Time$
  Text W - 4, 4, clock, RT, 4, 1, RGB(white), RGB(black)
  LcdShow W - 90, 2, 90, 20
End Sub

' ---- below the picture, in this window only
Sub Instructions
  Box 0, H, W, MM.VRes - H, 0, , RGB(0, 0, 64)
  Tell 8, "The picture above is also on the 4-inch display.", RGB(white)
  Tell 24, "Draw there with a pen. Touch a colour, a size or CLEAR.", RGB(white)
  Tell 40, "Keys: C press the crosses again, Q quit", RGB(white)
  Tell 64, "A whole picture took " + Str$(took / 1000, 1, 2) + " seconds to send.", RGB(cyan)
  If took > 2000 Then Tell 80, "Linux's SPI is off: see the start of this program.", RGB(yellow)
End Sub

Sub Tell(below As integer, words As string, c As integer)
  Text 6, H + below, words, LT, 1, 1, c, RGB(0, 0, 64)
End Sub

' ==== the touch chip ====

' ---- three crosses give the scale; it is kept in a file for the next time
Sub PressCrosses
  Local integer i, px(2) = (40, 440, 40), py(2) = (40, 40, 280)
  Local float u(2), v(2), d
  Do
    Box 0, 0, W, MM.VRes, 0, , RGB(black)
    Text W \ 2, 150, "Hold a pen on each cross", CM, 4, 1, RGB(white)
    Text W \ 2, 175, "until it goes away", CM, 4, 1, RGB(white)
    Text 6, H + 8, "Press the three crosses on the 4-inch display.", LT, 1, 1, RGB(yellow)
    LcdShow 0, 0, W, H
    For i = 0 To 2
      Cross px(i), py(i), RGB(yellow)
      Do While Pin(TOUCHED) = 0                 ' (the pen is still there from the last one)
      Loop
      Pause 200
      Do
        Do While Pin(TOUCHED)
          Pause 5
        Loop
        Pause 300                               ' it takes this long to press properly
      Loop Until TouchRaw(u(i), v(i))
      Cross px(i), py(i), RGB(black)
    Next
    d = (u(0) - u(2)) * (v(1) - v(2)) - (u(1) - u(2)) * (v(0) - v(2))
  Loop Until Abs(d) > 1000000                   ' three good ones are far apart: 8 million here
  ax = ((px(0) - px(2)) * (v(1) - v(2)) - (px(1) - px(2)) * (v(0) - v(2))) / d
  bx = ((u(0) - u(2)) * (px(1) - px(2)) - (u(1) - u(2)) * (px(0) - px(2))) / d
  cx = px(2) - ax * u(2) - bx * v(2)
  ay = ((py(0) - py(2)) * (v(1) - v(2)) - (py(1) - py(2)) * (v(0) - v(2))) / d
  by = ((u(0) - u(2)) * (py(1) - py(2)) - (u(1) - u(2)) * (py(0) - py(2))) / d
  cy = py(2) - ay * u(2) - by * v(2)
  Open saved For Output As #1
  Print #1, Str$(ax, 0, 9) + "," + Str$(bx, 0, 9) + "," + Str$(cx, 0, 4)
  Print #1, Str$(ay, 0, 9) + "," + Str$(by, 0, 9) + "," + Str$(cy, 0, 4)
  Close #1
  Do While Pin(TOUCHED) = 0
  Loop
End Sub

Sub Cross(px As integer, py As integer, c As integer)
  Line px - 15, py, px + 15, py, 1, c
  Line px, py - 15, px, py + 15, 1, c
  LcdShow px - 16, py - 16, 33, 33
End Sub

' ---- is the display touched, and where?
Function TouchAt(px As integer, py As integer) As integer
  Local float u, v
  If Pin(TOUCHED) Then Exit Function
  If Not down Then Pause 40                     ' the first moment of a touch gives a wrong place
  If Not TouchRaw(u, v) Then Exit Function
  px = Max(0, Min(W - 1, ax * u + bx * v + cx))
  py = Max(0, Min(H - 1, ay * u + by * v + cy))
  TouchAt = 1
End Function

' ---- the chip's own numbers, 0 to 4095: the middle one of seven, and only if the seven agree
Function TouchRaw(u As float, v As float) As integer
  Local integer i, a(6), b(6)
  SPI Close
  SPI Open TOUCHSPEED, 0, 8
  For i = -2 To 6                               ' (the first two of each kind are not used)
    a(Max(i, 0)) = TouchAsk(&hD3)
  Next
  For i = -2 To 6
    b(Max(i, 0)) = TouchAsk(&h93)
  Next
  i = TouchAsk(&h80)                            ' let the chip rest: now pin 11 says again whether it is touched
  LcdSpi
  Pause 1
  If Pin(TOUCHED) Then Exit Function            ' the pen has gone in the meantime
  Sort a()
  Sort b()
  u = a(3)
  v = b(3)
  TouchRaw = a(5) - a(1) < 60 And b(5) - b(1) < 60
End Function

Function TouchAsk(what As integer) As integer
  Local integer high, low
  Pin(TOUCH) = 0
  high = SPI(what)
  high = SPI(0)
  low = SPI(0)
  Pin(TOUCH) = 1
  TouchAsk = ((high << 8) Or low) >> 3 And 4095
End Function

' ---- the chip can measure its own temperature, touched or not: nothing else gives such a number
Function TouchThere() As integer
  Local integer n
  SPI Close
  SPI Open TOUCHSPEED, 0, 8
  n = TouchAsk(&h87)
  n = TouchAsk(&h87)
  TouchThere = n > 200 And n < 2500
  n = TouchAsk(&h80)
  LcdSpi
End Function

' ==== the display ====

Sub LcdOpen
  Local integer command, count, i, value
  SetPin DISPLAY, DOUT
  Pin(DISPLAY) = 1                              ' 1 is not selected
  SetPin TOUCH, DOUT
  Pin(TOUCH) = 1
  SetPin DC, DOUT
  SetPin RESET, DOUT
  SetPin TOUCHED, DIN, PULLUP
  SPI Open LCDSPEED, 0, 16

  Pin(RESET) = 0
  Pause 50
  Pin(RESET) = 1
  Pause 150
  Restore startup
  Do
    Read command, count
    If command < 0 Then Exit Do
    LcdCommand command
    For i = 1 To count
      Read value
      SPI Write 1, value
    Next
    Pin(DISPLAY) = 1
    If command = &h11 Then Pause 150            ' it needs this to wake up
  Loop
  LcdCommand &h36                               ' which way up, and red before blue
  SPI Write 1, WAYUP
  Pin(DISPLAY) = 1
End Sub

Sub LcdClose
  SPI Close
  SetPin DISPLAY, OFF
  SetPin TOUCH, OFF
  SetPin DC, OFF
  SetPin RESET, OFF
  SetPin TOUCHED, OFF
End Sub

Sub LcdSpi                                      ' from the touch chip's speed back to the display's
  SPI Close
  SPI Open LCDSPEED, 0, 16
End Sub

' ---- a command; what follows is its data, until pin 24 is 1 again
Sub LcdCommand(command As integer)
  Pin(DISPLAY) = 0
  Pin(DC) = 0
  SPI Write 1, command
  Pin(DC) = 1
End Sub

' ---- send a part of the picture to the display: everything that you draw is seen there only after this
Sub LcdShow(left As integer, top As integer, wide As integer, high As integer)
  Local integer x1 = Max(0, left), x2 = Min(W, left + wide) - 1
  Local integer y1 = Max(0, top), y2 = Min(H, top + high) - 1
  Local integer row, n = x2 - x1 + 1, start = MM.Info(PAGE ADDRESS 0)
  If n < 1 Or y2 < y1 Then Exit Sub
  LcdCommand &h2A                               ' from which column to which,
  SPI Write 4, x1 >> 8, x1 And 255, x2 >> 8, x2 And 255
  Pin(DISPLAY) = 1
  LcdCommand &h2B                               ' and from which line to which
  SPI Write 4, y1 >> 8, y1 And 255, y2 >> 8, y2 And 255
  Pin(DISPLAY) = 1
  LcdCommand &h2C                               ' here are the dots
  For row = y1 To y2
    Memory Unpack start + (row * MM.HRes + x1) * 2, dots(), n, 16
    SPI Write n, dots()
  Next
  Pin(DISPLAY) = 1
End Sub

' ---- how the display is started: a command, how many numbers follow it, and the numbers
startup:
Data &hB0, 1, 0
Data &h11, 0
Data &h3A, 1, &h55
Data &hC2, 1, &h44
Data &hC5, 4, 0, 0, 0, 0
Data &hE0, 15, &h0F, &h1F, &h1C, &h0C, &h0F, &h08, &h48, &h98, &h37, &h0A, &h13, &h04, &h11, &h0D, 0
Data &hE1, 15, &h0F, &h32, &h2E, &h0B, &h0D, &h05, &h47, &h75, &h37, &h06, &h10, &h03, &h24, &h20, 0
Data &hE2, 15, &h0F, &h32, &h2E, &h0B, &h0D, &h05, &h47, &h75, &h37, &h06, &h10, &h03, &h24, &h20, 0
Data &h11, 0
Data &h29, 0
Data -1, 0
