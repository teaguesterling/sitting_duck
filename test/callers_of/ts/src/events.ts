import { Ctx } from './ctx';

export function emitEvent(ctx: Ctx, name: string): void {
    ctx.log.push(name);
}

export function emitEventBatch(ctx: Ctx, n: number): void {
    ctx.count += n;
}
