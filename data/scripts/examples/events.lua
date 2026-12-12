-- Prints every event as it happens: run("examples/events"), then stop it with
-- off(id) or turn developer mode off.

for _, event in ipairs({"load", "region", "hour", "hero_death", "quest", "combat", "use"}) do
  local id = on(event, function(...) print(event, ...) end)
  print(event, "id " .. id)
end

-- hit comes before the damage: e.damage can be changed, e.cancel = true
local id = on("hit", function(e)
  local attacker = e.attacker and tostring(e.attacker) or "nothing"
  print("hit", tostring(e.target), "by " .. attacker, e.damage)
end)
print("hit", "id " .. tostring(id))

-- death: e.killer is who attacked the creature last, if anyone did
local died = on("death", function(e)
  print("death", tostring(e.target), "after " .. tostring(e.killer))
end)
print("death", "id " .. tostring(died))

-- pickup: e.item goes into the inventory of e.creature, e.cancel = true
-- leaves it where it is
local picked = on("pickup", function(e)
  print("pickup", tostring(e.item), "by " .. tostring(e.creature))
end)
print("pickup", "id " .. tostring(picked))


-- xp: e.kind is general, strength, skill or will, e.amount can be changed
local gained = on("xp", function(e)
  print("xp", e.kind, e.amount)
end)
print("xp", "id " .. tostring(gained))
