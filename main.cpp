#include<iostream>
#include "quickjs.h"
#include <cstring>
#include <SDL3/SDL.h>

int main(){

    std::cout<<"SDL " << SDL_GetVersion() << "\n";

    JSRuntime* jsrt = JS_NewRuntime();
    JSContext* ctx = JS_NewContext(jsrt);
    
    const char* jsCode = " 3 == '3'";
    JSValue result = JS_Eval(ctx, jsCode, std::strlen(jsCode), "<input>", JS_EVAL_TYPE_GLOBAL);

    int32_t n = 0;

    JS_ToInt32(ctx, &n, result);
    std::cout<<n<<"\n";

    JS_FreeValue(ctx, result);
    JS_FreeContext(ctx);
    JS_FreeRuntime(jsrt);
    return 0;
}
