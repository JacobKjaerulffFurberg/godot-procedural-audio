class_name Synth
extends RefCounted

## One synth in the rack: its native engine, the player feeding it audio, a
## display name, an armed (master-unmuted) flag, and its patch data.
##
## [member patch] is the serialisable patch description (modules, connections,
## globals) — kept as a [Dictionary] because it round-trips through JSON for
## save/load. Everything else is statically typed.

## The native modular synth engine (an [AudioStream]).
var engine: SynthEngine

## The player that streams [member engine]'s output to the audio bus.
var player: AudioStreamPlayer

## Name shown in the rack bar.
var synth_name: String

## When [code]false[/code] the engine is muted (keyboard and sequencers silent).
var armed: bool = true

## Polyphony: how many notes can sound at once (1 = monophonic .. 32).
var voices: int = 16

## Patch description: [code]{ next_id, globals, modules, connections }[/code].
var patch: Dictionary = {}

func _init(p_name: String) -> void:
	synth_name = p_name
