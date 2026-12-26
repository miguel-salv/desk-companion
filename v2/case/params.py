"""Every key size for the v2 case, in mm. Change numbers here, then re-run layout.py, front_test.py and case.py.

Axes: X = viewer's right (0 = middle), Y = depth from the front face, Z = height from the body's underside.
Board positions are (u, w) from the centre of the glass, seen from the front: u right, w up.

Tags:  [PUB] published drawing   [V1] measured from v1/case   [PHOTO] scaled off a Waveshare photo, about +/-1
       [PICK] my choice          [GUESS] unknown until the part is measured
"""

# ---- Body ----
BODY_W, BODY_H = 98.0, 110.0   # [PICK] v1 80 x 90, scaled about 22%
BODY_D = 75.0                  # [PICK] 80 with the lid, which gives v1's depth-to-width shape
WALL = 2.0                     # [V1]
LID_T = 5.0                    # [V1] lid thickness behind the body
LID_LIP = (6.0, 2.5, 0.5)      # [V1] lip length, lip thickness, gap to the wall
CORNER_R = 3.0                 # [V1] rounding of the outside edges
LID_SCREW_X = 26.0             # [PICK] two M2 screws up through the underside, left and right of the middle
LID_CLIP = 1.2                 # [PICK] ridge on the lid's top lip that hooks into the top wall

# ---- Fit ----
GLASS_CLEAR = 0.4              # [PICK] gap on each side of the glass
OPENING_MARGIN = 0.5           # [PICK] opening beyond the picture. Keep it >= GLASS_CLEAR
GLASS_FRONT_GAP = 0.3          # [PICK] thin foam tape, so the front never presses on the glass

# ---- Board: Waveshare ESP32-S3-Touch-LCD-3.5, SKU 30733 ----
GLASS_W, GLASS_H, GLASS_R, GLASS_T = 92.44, 61.00, 6.0, 1.10   # [PUB]
PICTURE_W, PICTURE_H = 73.44, 48.96                            # [PUB]
BOARD_D = 11.5                 # [PUB] glass front to the ends of the mounting posts
PCB_BACK = 7.5                 # [PUB] glass front to the back of the circuit board
HOLES_W, HOLES_H = 72.0, 48.5  # [PUB] M2 threaded posts, open at the BACK
GLASS_BOTTOM = 10.0            # [PICK] height of the glass's lower edge
# The board is mounted turned 180 degrees: buttons down, USB on the viewer's left.
USB_MOUTH_U, USB_W = -39.9, 0.0                  # [PHOTO]
USB_DEPTH = 9.1                                  # [PHOTO] glass front to the middle of the socket
BUTTON_U = {"PWR": -25.0, "RESET": -16.5, "BOOT": -8.0}        # [PUB]
BUTTON_TIP_W, BUTTON_DEPTH = -26.0, 8.5          # [PHOTO]
LCD = (-44.5, 40.5, -28.5, 28.5)                 # [PHOTO] screen and its ribbon, behind the glass
LCD_BACK = 5.8                                   # [PHOTO] glass front to the back of the ribbon
PCB = (-39.4, 38.9, -27.0, 27.0)                 # [PHOTO] u0, u1, w0, w1
HEADER = (-20.7, 21.0, 20.9, 26.1)               # [PHOTO]
SD_SLOT = (17.1, 33.6, -26.6, -12.0)             # [PHOTO]
ANTENNA = (36.7, 38.7, -4.0, 4.0)                # [PHOTO]
MIC = (-36.9, 17.2)            # [PHOTO] microphone's sound hole. It faces the back of the case
MIC_PATH = (-1.2, 1.2, -1.8, 2.4)                # [PICK] space kept open behind it: u0, u1, w0, w1 from MIC
RTC_SOCKET = (-33.3, -28.9, 20.8, 25.6)          # [PHOTO] clock battery socket
HEADER_PLUG = 15.0             # [GUESS] room behind the header for jumper plugs

# ---- Screws and brackets ----
SCREW_CLEAR, SCREW_PILOT = 2.4, 1.6              # [PICK] M2 through hole, M2 into plastic
POST_R, POST_W = 3.0, 35.4                       # [PICK] printed posts, above and below the glass
STRAP_W, STRAP_T = 7.0, 3.0                      # [PICK]
NOTCH_CLEAR = 1.2              # [PICK] left bracket's gap to the microphone and battery socket. Covers the [PHOTO] error
ARM_W = 4.0                    # [PICK] left bracket's arm around the outside of the microphone
SCREW_RING = 4.0               # [PICK] plastic kept around the left bracket's upper board screw, across. The board's post is there too

# ---- USB-C cable ----
USB_SLOT_W, USB_SLOT_H = 16.0, 10.0              # [PICK] opening, with about 1.8 to spare each way around the plug
PLUG_W, PLUG_H, PLUG_L = 12.35, 6.5, 25.0        # [GUESS] plastic part of a typical plug

# ---- Speaker: MEASURE THIS ----
SPK_L, SPK_H, SPK_T = 12.0, 10.0, 4.0            # [PHOTO] rough size of the small one in Waveshare's photo
SPK_MAX = (30.0, 30.0, 10.0)                     # [PICK] space kept free, so a bigger one still fits
SPK_Y, SPK_Z = 39.0, 40.0                        # [PICK] middle, on the right-hand wall, in line with the arms

# ---- Light sensor: Adafruit 4681 ----
SENSOR = (17.8, 25.4, 4.5)                       # [PUB] board, including parts. Long side runs front to back
SENSOR_HOLES = (12.70, 20.32)                    # [PUB]
SENSOR_Y = 40.0                                  # [PICK] middle, under the top wall
SENSOR_OPENING = 6.0                             # [PICK]
SENSOR_RAIL = (5.0, 3.2)                         # [GUESS] rail width and height. Height clears the sensor's plugs

# ---- Sound holes, the same on both sides ----
GRILLE_HOLE, GRILLE_PITCH, GRILLE_R = 2.0, 4.0, 12.1   # [PICK] hole size, spacing, patch radius
MIC_HOLE, MIC_HOLE_GAP = 2.0, 3.5                # [PICK] three small holes beside the microphone, left wall
SPK_CLEAR = 0.3                                  # [PICK] gap around the speaker in its holder

# ---- Arms and feet ----
PIN_HOLE = 2.0                                   # [PICK] for short pieces of 1.75 mm filament that line parts up
FEET_SHIFT = -7.0                                # [PICK] feet sit this far forward of the middle, so the front-heavy clock stays steady
BACK_BAR = (40.0, 10.0, BODY_D - 8)                    # [PICK] width, depth, middle. Low bar under the back, so taps don't rock the clock

# ---- Other ----
BUTTON_HOLE = 3.5                                # [PICK] for a straightened paper clip, with room to aim
CLOCK_CELL = (20.0, 20.0, 6.0)                   # [GUESS] space for the clock chip's backup battery

# ---- Worked out from the above ----
SX, SZ = BODY_W / 80.0, BODY_H / 90.0
IN_X = BODY_W / 2 - WALL
GLASS_Y = WALL + GLASS_FRONT_GAP                 # front of the glass
GLASS_Z = GLASS_BOTTOM + GLASS_H / 2             # middle of the glass
STRAP_Y = GLASS_Y + BOARD_D                      # front of the brackets
OPEN_W, OPEN_H = PICTURE_W + 2 * OPENING_MARGIN, PICTURE_H + 2 * OPENING_MARGIN
