package app

import (
    ev "example.com/kit/events"
    "example.com/kit/audit"
)

func ViaAlias() { ev.EmitEvent("x") }
func Homonym() { audit.EmitEvent("x") }
