-- Sounds of the game: run("examples/sound"). The name is the event as the tip of
-- a row on the sounds page shows it.
local hum = hero:play_sound("CS_HERO_ABILITY_SLOW_TIME_CONTINUOUS", 0.6)

-- a looped one goes on until it is stopped
wait(5)
hum:stop()

-- others can sound too, the sound comes from where they stand
local near = world:nearby({ radius = 15, kind = "creature" })[1]
if near then
  local sound = near:play_sound("CS_HERO_ABILITY_LIGHTNING_CONTINUOUS")
  wait(3)
  sound:stop()
end
