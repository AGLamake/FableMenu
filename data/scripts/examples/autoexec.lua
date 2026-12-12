-- Copy this file to FableMenu\scripts\autoexec.lua: it runs when the console
-- starts, a good place for what should always be on.

-- runs again after every loaded save
on("load", function()
  notify("Save loaded")
end)

-- F6 runs the countdown of boss.lua; a key the menu uses is refused
bind("F6", "examples/boss")
