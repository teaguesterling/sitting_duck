package main

func EmitEvent(i int) {}

func ApplyShard(items []int) {
	each(items, func(i int) { EmitEvent(i) })
}

func each(items []int, f func(int)) {}
