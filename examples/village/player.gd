extends CharacterBody2D

@export var speed: float = 300.0

func _physics_process(delta):
	var input_vector := Vector2(
		Input.get_axis("ui_left", "ui_right"),
		Input.get_axis("ui_up", "ui_down")
	)

	velocity = input_vector.normalized() * speed
	move_and_slide()
