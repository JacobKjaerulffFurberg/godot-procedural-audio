extends SceneTree

# Headless smoke test: confirms the native SynthEngine class is registered
# and callable. Run with:
#   godot --headless --path . -s test_synth.gd
func _init():
	var e := SynthEngine.new()
	print("[test] ", e.version())
	quit()
