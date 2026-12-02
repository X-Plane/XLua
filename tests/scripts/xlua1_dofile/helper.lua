-- A file that the script xlua1_dofile runs with dofile.
helper_saw_main_value = main_value
helper_value = 5
helper_dataref = create_dataref("xluatest/dofile/helper", "number")

function helper_add(a, b)
	return a + b
end
