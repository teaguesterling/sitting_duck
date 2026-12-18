use crate::Ctx;

pub fn tick(ctx: &mut Ctx, n: u32) {
    ctx.count += n;
}

pub fn try_emit_event(ctx: &mut Ctx, n: u32) {
    ctx.count += n;
}
