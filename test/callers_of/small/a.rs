use crate::events;
use crate::events::emit_event as notify;
use crate::audit;

fn via_alias() { notify("x"); }
fn via_module() { events::emit_event("x"); }
fn homonym() { audit::emit_event("x"); }
fn via_path() { crate::events::emit_event("x"); }
fn plain() { emit_event("x"); }
