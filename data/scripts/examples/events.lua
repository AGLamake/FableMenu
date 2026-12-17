-- Prints every event as it happens: run("examples/events"), then stop it with
-- off(id) or turn developer mode off. A handler gets one table, e.

local fields = {
  load = {},
  hero_death = {},
  region = { "region", "previous" },
  hour = { "hour" },
  quest = { "id", "status", "previous" },
  combat = { "fighting" },
  use = { "thing" },
  -- hit comes before the damage: e.damage can be changed, e.cancel = true
  hit = { "target", "attacker", "damage" },
  -- e.killer is who attacked the creature last, if anyone did
  death = { "target", "killer" },
  -- e.item goes into the inventory of e.creature, e.cancel = true leaves it
  -- where it is
  pickup = { "item", "creature" },
  -- e.kind is general, strength, skill or will, e.amount can be changed
  xp = { "kind", "amount" },
}

for event, names in pairs(fields) do
  local id = on(event, function(e)
    local line = { event }
    for _, name in ipairs(names) do
      line[#line + 1] = name .. "=" .. tostring(e[name])
    end
    print(table.unpack(line))
  end)
  print(event, "id " .. tostring(id))
end
