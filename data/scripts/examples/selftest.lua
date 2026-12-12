-- Checks that the console keeps scripts in bounds: run("examples/selftest")

local function check(ok, what)
  if not ok then
    print("selftest: " .. what)
    error("selftest failed", 0)
  end
end

check(io == nil and os.execute == nil and os.remove == nil, "files and programs are reachable")
check(dofile == nil and loadfile == nil and package == nil and debug == nil, "libraries are reachable")
check(load(string.dump(function() end)) == nil, "compiled code loads")
check(not pcall(setmetatable, {}, { __gc = print }), "finalizers are allowed")

local woke = false
spawn(function()
  wait_frames(1)
  woke = true
end)
wait(0.5)
check(woke, "wait does not wake up")

print("the next error is expected:")
local endless = spawn(function() while true do end end)
wait(0.5)
check(stop(endless) == 0, "an endless loop is not stopped")

print("selftest: ok")
