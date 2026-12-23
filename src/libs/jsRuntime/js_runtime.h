#pragma once

#include <memory>
#include <string>

struct JSRuntime;
struct JSContext;

class JsRuntime {
public:
    JsRuntime();
    void evaluate(const std::string& source);

private:
    std::unique_ptr<JSRuntime, void (*)(JSRuntime*)> runtime;
    std::unique_ptr<JSContext, void (*)(JSContext*)> context;
};
