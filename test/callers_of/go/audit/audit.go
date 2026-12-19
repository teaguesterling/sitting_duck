package audit

func EmitEvent(ctx *Ctx, name string) {
    ctx.Audit = append(ctx.Audit, name)
}
