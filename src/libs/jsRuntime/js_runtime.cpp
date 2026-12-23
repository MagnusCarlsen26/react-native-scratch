#include "js_runtime.h"

#include <iostream>
#include <new>

#include "quickjs.h"

namespace {

struct ScopedValue {
    JSContext* context;
    JSValue value;

    ScopedValue(JSContext* context, JSValue value) : context(context), value(value) {}
    ~ScopedValue() { JS_FreeValue(context, value); }

    ScopedValue(const ScopedValue&) = delete;
    ScopedValue& operator=(const ScopedValue&) = delete;
};

void printValue(JSContext* context, JSValue value, std::ostream& output) {
    std::size_t length = 0;
    if (const char* text = JS_ToCStringLen(context, &length, value)) {
        output << "QuickJS: ";
        output.write(text, static_cast<std::streamsize>(length)) << std::endl;
        JS_FreeCString(context, text);
    }
}

} // namespace

JsRuntime::JsRuntime()
    : runtime(JS_NewRuntime(), JS_FreeRuntime),
      context(runtime ? JS_NewContext(runtime.get()) : nullptr, JS_FreeContext) {
    if (!context) {
        throw std::bad_alloc();
    }
}

void JsRuntime::evaluate(const std::string& source) {
    JSContext* ctx = context.get();
    const ScopedValue result{
        ctx, JS_Eval(ctx, source.c_str(), source.size(), "<eval>", JS_EVAL_TYPE_GLOBAL)
    };

    if (JS_IsException(result.value)) {
        const ScopedValue exception{ctx, JS_GetException(ctx)};
        printValue(ctx, exception.value, std::cerr);
        return;
    }

    printValue(ctx, result.value, std::cout);
}
