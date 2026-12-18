import { Ctx } from './ctx';

export function emitEvent(ctx: Ctx, name: string): void {
    ctx.audit.push(name);
}
