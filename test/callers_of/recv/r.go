package app

func a() { New().EmitEvent() }
func b() { x().y().EmitEvent() }
func c() { a.b().EmitEvent() }
