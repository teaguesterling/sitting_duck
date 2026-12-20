async function a() { f(await
    g()).emitEvent(); }
function b() { f(new
    Foo()).emitEvent(); }
