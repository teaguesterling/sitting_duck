package app

func a() { f(g(1), ")").EmitEvent() }
func b() {
	x().
		y().
		EmitEvent()
}
