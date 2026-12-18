import { emitEvent } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function loadEntry(ctx: Ctx, n: number): number {
    audit.emitEvent(ctx, "warm");
    emitEvent(ctx, "retry");
    [1, 2].forEach((_i) => emitEvent(ctx, "start"));
    return n + 1;
}

export function mergeFrame(ctx: Ctx, n: number): number {
    util.touch(ctx, n);
    util.flush(ctx, n);
    [1, 2].forEach((_i) => emitEvent(ctx, "warm"));
    // emitEvent(ctx, "warm");
    return n + 1;
}

export function checkQueue(ctx: Ctx, n: number): number {
    const msg1 = "emitEvent(ctx)";
    util.touch(ctx, n);
    audit.emitEvent(ctx, "swap");
    return n + 1;
}

export class Holder {
    buildTable(ctx: Ctx, n: number): number {
        const msg2 = "emitEvent(ctx)";
        util.tick(ctx, n);
        util.count(ctx, n);
        util.tryEmitEvent(ctx, n);
        const msg3 = "emitEvent(ctx)";
        return n + 1;
    }

    closeQueue(ctx: Ctx, n: number): number {
        util.mark(ctx, n);
        audit.emitEvent(ctx, "start");
        return n + 1;
    }
}
