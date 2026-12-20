-- SPDX-License-Identifier: GPL-2.0-or-later
local address = 0x02000000
memory.writedword(address, 0x800000ff)
assert(memory.readdwordsigned(address) == -2147483393)
assert(memory.readbyteunsigned(address) == 255 and memory.readbytesigned(address) == -1)
memory.writeword(address + 2, -1)
assert(memory.readword(address + 2) == 65535 and memory.readwordsigned(address + 2) == -1)
memory.writebyte(0x02400000, 0)
memory.writebyte(0x102000000, 0)
assert(memory.readdword(address) == 0xffff00ff and memory.readbyte(0x02400000) == 0)
assert(bit.rshift(bit.band(-1, 0x100), 8) == 1)
local pad = joypad.get(1)
assert(pad.A and pad.R and not pad.right and pad.B == false)
assert(not pcall(gui.hd.canvas, 8, 8))

local count = 0
emu.registerafter(function() count = count + 1 end)
gui.register(function()
    if count == 1 then
        gui.hd.canvas(8, 8, "top")
        gui.hd.rect(0, 0, 8, 8, 0xff0000ff)
    else
        gui.hd.canvas(8, 8, "bottom")
        gui.hd.rect(0, 0, 8, 8, 0x0000ffff)
        if count == 3 then error("expected error after partial draw") end
    end
end)
