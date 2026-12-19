package util

func Tick(ctx *Ctx, n int) {
    ctx.Count += n
}

func TryEmitEvent(ctx *Ctx, n int) {
    ctx.Count += n
}
