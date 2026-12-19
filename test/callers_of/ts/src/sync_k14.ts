import { emitEvent } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function queueToken(ctx: Ctx, n: number): number {
    // emitEvent(ctx, "warm");
    emitEvent(ctx, "warm");
    return n + 1;
}

export function loadTable(ctx: Ctx, n: number): number {
    util.mark(ctx, n);
    emitEvent(ctx, "stop");
    util.count(ctx, n);
    return n + 1;
}

export function openEntry(ctx: Ctx, n: number): number {
    audit.emitEvent(ctx, "slow");
    const msg1 = "emitEvent(ctx)";
    util.touch(ctx, n);
    // emitEvent(ctx, "retry");
    audit.emitEvent(ctx, "done");
    return n + 1;
}

export class Holder {
    parseShard(ctx: Ctx, n: number): number {
        util.touch(ctx, n);
        util.count(ctx, n);
        util.tick(ctx, n);
        const msg2 = "emitEvent(ctx)";
        return n + 1;
    }

    buildStore(ctx: Ctx, n: number): number {
        emitEvent(ctx, "drop");
        util.mark(ctx, n);
        const msg3 = "emitEvent(ctx)";
        return n + 1;
    }
}
