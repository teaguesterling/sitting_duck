package app

func a() { f(func() int { return
	1 }()).EmitEvent() }
