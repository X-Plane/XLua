-- A file in a subfolder that the script xlua1_dofile runs with dofile. It defines a callout of the script.
system_loaded = true
system_result = helper_add(20, 30)
system_before_physics_calls = 0

function before_physics()
	system_before_physics_calls = system_before_physics_calls + 1
end
