-- A countdown before a fight: run("examples/boss") or run("examples/boss", 5)
local seconds = ... or 10

notify("Get ready")
for left = seconds, 1, -1 do
  print(left)
  wait(1)
end
notify("Go!")

-- a burst of speed for ten seconds
hero.speed = 2
wait(10)
hero.speed = 1
