use crate::Ctx;

pub fn emit_event(ctx: &mut Ctx, name: &str) {
    ctx.audit.push(name.to_string());
}
