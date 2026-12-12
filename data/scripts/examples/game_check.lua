-- Calls the game.* functions that only read or show something and prints what
-- failed: run("examples/game_check"). The ones that change the save are left
-- out, try them one by one in a new save slot.

local failed = 0
local function check(name, ...)
  local result = table.pack(pcall(game[name], ...))
  if result[1] then
    print(name, table.unpack(result, 2, result.n))
  else
    failed = failed + 1
    print(name .. ": " .. result[2])
  end
  wait(0.2)
  return table.unpack(result, 2, result.n)
end

local pos = hero.pos
local timer = check("register_timer")
check("set_timer", timer, 30)
check("get_timer", timer)
check("deregister_timer", timer)
check("set_creature_creation_delay", 1)
check("reset_creature_creation_delay")
check("message", "message", 2)
check("title", "title", 2)
check("is_info_safe")
check("is_on_quest")
check("is_in_cutscene")
check("is_danger_music")
check("is_saving_enabled")
check("is_camera_scripted")
check("is_on_screen", pos)
check("guild_seal")
check("minimap_graphic", "no such graphic")
check("display_time", true)
check("display_time", false)
check("display_money_bag", true)
check("display_money_bag", false)
check("danger_music", true)
check("danger_music", false)
check("camera_shake", 1, 1)
check("camera_earthquake", pos, 1, 1)
check("sheathe_weapons")
check("teleport_followers")
check("fade_out", 0.5, 0.5)
check("fade_in")

local npc = world.find("CREATURE_VILLAGER_MALE")[1] or world.find("CREATURE_VILLAGER_FEMALE")[1]
if npc then
  check("opinion", npc, 0)
  check("attitude", npc)
  check("attitude_name", npc)
else
  print("no villager here, opinion is not checked")
end

print(failed == 0 and "game_check: ok" or "game_check: " .. failed .. " failed")
