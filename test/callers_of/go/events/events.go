package events

func EmitEvent(ctx *Ctx, name string) {
    ctx.Log = append(ctx.Log, name)
}

func EmitEventBatch(ctx *Ctx, n int) {
    ctx.Count += n
}
