#include <cstdio>
#include <iostream>
#include <Reader.h>
#include <Expander.h>
#include <Analyzer.h>
#include <Evaluator.h>
#include <string>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif
using namespace Datum_Utility;
const bool interactive =
#ifdef _WIN32
    _isatty(_fileno(stdin)) != 0;
#else
    isatty(fileno(stdin)) != 0;
#endif
int main() {
    Frame::CompileEnv compile_env;
    auto env = Evaluator::make_global_environment(compile_env);
    Reader::CharStream input(std::cin);
    Expander::Expander expander;
    while (true) {
    // 交互模式：先输出提示符并刷新，再等待 peek()
    if (interactive) std::cout << "scheme> " << std::flush;
    if (input.peek() == -1) break;
    // 非交互模式：确认未到 EOF 再输出提示符（也可省略此行，非交互时不输出提示符）
    if (!interactive) std::cout << "scheme> " << std::flush;
    try {
            Datum d = Reader::read_datum(input);
            auto expanded = expander.expand_top_level(d);
            if (!expanded) continue;//不是表达式而是宏定义
            expander.register_aliases(compile_env);
            auto ast = Analyzer::analyze(*expanded, compile_env);
            Datum v = Evaluator::evaluate(*ast.get(), *env, true);
            if (v.getType() != Datum_Type::D_Void) {
                v.base->write(std::cout);
                std::cout << '\n';
            } 
        } catch (const std::exception& e) {
                if (input.peek() == -1) break;
                std::cerr << e.what() << '\n';
            }    
    // 在这里继续完成读取（Reader）、分析（Analyzer）、求值（Evaluator）与输出/错误恢复逻辑
    }
    return 0;
}
