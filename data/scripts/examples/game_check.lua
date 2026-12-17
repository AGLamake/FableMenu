-- Goes through the parts of the API that only read or show something and prints
-- what failed: run("examples/game_check"). The ones that change the save are
-- left out, try them one by one in a new save slot.

local failed = 0
local function check(name, fn)
  local result = table.pack(pcall(fn))
  if result[1] then
    print(name, table.unpack(result, 2, result.n))
  else
    failed = failed + 1
    print(name .. ": " .. tostring(result[2]))
  end
  wait(0.2)
  return table.unpack(result, 2, result.n)
end

local pos = hero.pos
check("timer", function()
  local timer = timers:create()
  timer.seconds = 30
  local left = timer.seconds
  timer:remove()
  return left
end)
check("spawn delay", function()
  world.creature_spawn_delay = 1
  world:reset("creature_spawn_delay")
end)
check("message", function() screen:message("message", 2) end)
check("title", function() screen:title("title", 2) end)
check("info message allowed", function() return screen.info_allowed end)
check("on quest", function() return quests.on_quest end)
check("cutscene", function() return game.cutscene.playing end)
check("combat music", function() return game.combat_music end)
check("can save", function() return game.can_save end)
check("camera scripted", function() return camera.scripted end)
check("camera sees", function() return camera:sees(pos) end)
check("guild seal", function() return world.guild_seal.pos, world.guild_seal.angle end)
check("minimap graphic", function() return screen:minimap_graphic("no such graphic") end)
check("clock", function()
  screen.clock = true
  wait(1)
  screen.clock = false
end)
check("money bag", function()
  screen.money_bag = true
  wait(1)
  screen.money_bag = false
end)
check("combat music on and off", function()
  game.combat_music = true
  wait(2)
  game.combat_music = false
end)
check("camera shake", function() camera:shake(1, 1) end)
check("earthquake", function() camera:earthquake(pos, 1, 1) end)
check("sheathe", function() hero.weapons:sheathe() end)
check("followers", function() hero:gather_followers() end)
check("fade out", function() screen:fade_out(0.5, 0.5) end)
check("fade in", function() screen:fade_in() end)

local npc = world:find("CREATURE_VILLAGER_MALE")[1] or world:find("CREATURE_VILLAGER_FEMALE")[1]
if npc then
  check("opinion", function() return npc:opinion(0) end)
  check("attitude", function() return npc.attitude.id, npc.attitude.name end)
else
  print("no villager here, opinion is not checked")
end

print(failed == 0 and "game_check: ok" or "game_check: " .. failed .. " failed")
