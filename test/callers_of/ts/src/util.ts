import { Ctx } from './ctx';

export function tick(ctx: Ctx, n: number): void {
    ctx.count += n;
}

export function tryEmitEvent(ctx: Ctx, n: number): void {
    ctx.count += n;
}
