import struct
with open("output.raw", "rb") as f:
    d = f.read()
vals = struct.unpack("<" + "h" * (len(d) // 2), d)
print("static const int16_t snd_my_sound[] = {")
print(",".join(map(str, vals)))
print("};")
print(f"static const uint32_t snd_my_sound_len = {len(vals)};")