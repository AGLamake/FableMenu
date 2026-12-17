-- A thing of your own: run("examples/sign") prints every thing you use, then
-- put its name or place below. off(id) removes a handler.

on("use", function(e)
  if e.thing then
    local pos = e.thing.pos
    print(e.thing.definition, "{" .. pos.x .. ", " .. pos.y .. ", " .. pos.z .. "}", world.region)
  end
end)

-- by name: every thing of the kind
on("use", "OBJECT_SIGNPOST2", function()
  screen:message("The sign has something new to say", 5)
end)

-- by place: one thing only, and with true the game's own action does not happen
-- on("use", { x = 0, y = 0, z = 0, radius = 2, region = "" }, function(e)
--   hero:give("OBJECT_APPLE_RED_01", 3)
--   world:create("CREATURE_NEW_CHICKEN_01", hero.pos)
--   hero.pos = { x = 0, y = 0, z = 0 }
-- end, true)
