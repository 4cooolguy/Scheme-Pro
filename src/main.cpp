#include <iostream>
#include <Reader.h>
#include <Analyzer.h>
#include <Evaluator.h>
#include <string>
using namespace Datum_Utility;
int main()
{
    Frame::CompileEnv compile_env;
    auto env = Evaluator::make_global_environment(compile_env);
    Reader::CharStream input(std::cin);
    while(1) {
        std::cout << ">" << std::flush;
        if (input.peek() == -1) break;
        try {
            Datum d = Reader::read_datum(input);
            auto ast = Analyzer::analyze(d, compile_env);
            Datum v = Evaluator::evaluate(*ast.get(), *env, true);
            if (v.getType() != Datum_Type::D_Void) {
                v.base->write(std::cout);
                std::cout << '\n';
            } 
        } catch (const std::exception& e) {
                if (input.peek() == -1) break;
                std::cerr << e.what() << '\n';
            }
        
    }
    return 0;
}
