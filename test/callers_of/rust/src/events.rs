use crate::Ctx;

pub fn emit_event(ctx: &mut Ctx, name: &str) {
    ctx.log.push(name.to_string());
}

pub fn emit_event_batch(ctx: &mut Ctx, n: u32) {
    ctx.count += n;
}
