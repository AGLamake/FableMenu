-- Prints every event as it happens: run("examples/events"), then stop it with
-- off(id) or turn developer mode off.

for _, event in ipairs({"load", "region", "hour", "hero_death", "quest", "combat"}) do
  local id = on(event, function(...) print(event, ...) end)
  print(event, "id " .. id)
end
