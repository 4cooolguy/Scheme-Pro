#include "Evaluator.h"
#include "Analyzer.h"
#include "Exception.h"

#include <ostream>
#include <stdexcept>
#include <utility>
#include <limits>
#include <numeric>

namespace {
    using namespace Datum_Utility;
    [[noreturn]] void evaluation_not_implemented()
    {
        throw std::logic_error("TODO Evaluation: evaluator is not implemented");
    }
    void chaifen(const Datum& da, long long& zi, long long& mu) {
        if (da.getType() == Datum_Type::D_Integer) {
            zi = static_cast<const IntegerDatum&> (*da.base).value;
            mu = 1;
        } else if (da.getType() == Datum_Type::D_Rational) {
            const auto& r = static_cast<const RationalNumberDatum&>(*da.base).value;
            zi = r.first;
            mu = r.second;
        } else {
            throw SchemeException::Unexpected_Type("+不是数字");
        }
    }
    Datum num_process(long long zi, long long mu) {
        if (mu == 0) throw SchemeException::Evaluator_Error("/0?");
        if (mu < 0) {
            mu = -mu;
            zi = -zi;
        }
        long long g = std::gcd(zi, mu);
        zi /= g, mu /= g;
        if (zi > std::numeric_limits<int>::max() || zi < std::numeric_limits<int>::min() ||
            mu > std::numeric_limits<int>::max() || mu < std::numeric_limits<int>::min())
            throw SchemeException::Evaluator_Error("溢出");
        if (mu == 1) return Datum(new IntegerDatum(static_cast<int>(zi)));
        else return Datum(new RationalNumberDatum({{static_cast<int>(zi), static_cast<int>(mu)}}));
    }
    Datum prim_add(const std::vector<Datum>& args) {
        Datum sum = Datum(new IntegerDatum(0));
        for (auto& a : args) {
            
            long long zi, mu, Zi, Mu;
            chaifen(a, zi, mu);
            chaifen(sum, Zi, Mu);
            sum = num_process(zi * Mu + Zi * mu, Mu * mu);
        }
        return sum;
    }
    Datum prim_minus(const std::vector<Datum>& args) {
        if (args.empty()) throw SchemeException::Evaluator_Error("没参数");
        if (args[0].getType() != Datum_Type::D_Integer && args[0].getType() != Datum_Type::D_Rational) 
            throw SchemeException::Evaluator_Error("不是数字");
        Datum sum = args[0];
        if (args.size () == 1) {
            long long zi, mu;
            chaifen(sum, zi, mu);
            sum = num_process(-zi, mu);
        } else for (int i = 1; i < args.size(); i++) {
                long long zi, mu, Zi, Mu;
                chaifen(args[i], zi, mu);
                chaifen(sum, Zi, Mu);
                sum = num_process(Zi * mu - zi * Mu, Mu * mu);
                }
        return sum;
    }
    Datum prim_multi(const std::vector<Datum>& args) {
        Datum sum = Datum(new IntegerDatum(1));
        for (auto& a : args) {
            long long zi, mu, Zi, Mu;
            chaifen(a, zi, mu);
            chaifen(sum, Zi, Mu);
            sum = num_process(Zi * zi, Mu * mu);
        }
        return sum;
    }
    Datum prim_divi(const std::vector<Datum>& args) {
        if (args.empty()) throw SchemeException::Evaluator_Error("/没参数");
        if (args[0].getType() != Datum_Type::D_Integer && args[0].getType() != Datum_Type::D_Rational) 
            throw SchemeException::Evaluator_Error("不是数字");
        Datum sum = args[0];
        if (args.size () == 1) {
            long long zi, mu;
            chaifen(sum, zi, mu);
            sum = num_process(mu, zi);
        } else for (int i = 1; i < args.size(); i++) {
                long long zi, mu, Zi, Mu;
                chaifen(args[i], zi, mu);
                chaifen(sum, Zi, Mu);
                sum = num_process(Zi * mu, Mu * zi);
                }
        return sum;
    }
    bool is_equal(long long zi, long long mu, long long Zi, long long Mu) {
        return Zi * mu == zi * Mu;
    } 
    bool is_less(long long zi, long long mu, long long Zi, long long Mu) {
        return Zi * mu < zi * Mu;
    }
    Datum prim_equal(const std::vector<Datum>& args) {
        if (args.size() < 2) throw SchemeException::Evaluator_Error("参数不够");
        Datum pre = args[0];
        for (int i = 1; i < args.size(); i++) {
            long long zi, mu, Zi, Mu;
            chaifen(args[i], zi, mu);
            chaifen(pre, Zi, Mu);
            if (!is_equal(zi, mu, Zi, Mu)) return Datum(new BooleanDatum(false));
            pre = num_process(zi, mu);
        }
        return Datum(new BooleanDatum(true));
    }
    Datum prim_less(const std::vector<Datum>& args) {
        if (args.size() < 2) throw SchemeException::Evaluator_Error("参数不够");
        Datum pre = args[0];
        for (int i = 1; i < args.size(); i++) {
            long long zi, mu, Zi, Mu;
            chaifen(args[i], zi, mu);
            chaifen(pre, Zi, Mu);
            if (!is_less(zi, mu, Zi, Mu)) return Datum(new BooleanDatum(false));
            pre = num_process(zi, mu);
        }
        return Datum(new BooleanDatum(true));
    }
    Datum prim_more(const std::vector<Datum>& args) {
        if (args.size() < 2) throw SchemeException::Evaluator_Error("参数不够");
        Datum pre = args[0];
        for (int i = 1; i < args.size(); i++) {
            long long zi, mu, Zi, Mu;
            chaifen(args[i], zi, mu);
            chaifen(pre, Zi, Mu);
            if (is_equal(zi, mu, Zi, Mu) || is_less(zi, mu, Zi, Mu)) return Datum(new BooleanDatum(false));
            pre = num_process(zi, mu);
        }
        return Datum(new BooleanDatum(true));
    }
    Datum prim_less_or_equal(const std::vector<Datum>& args) {
        if (args.size() < 2) throw SchemeException::Evaluator_Error("参数不够");
        Datum pre = args[0];
        for (int i = 1; i < args.size(); i++) {
            long long zi, mu, Zi, Mu;
            chaifen(args[i], zi, mu);
            chaifen(pre, Zi, Mu);
            if (!is_less(zi, mu, Zi, Mu) && !is_equal(zi, mu, Zi, Mu)) return Datum(new BooleanDatum(false));
            pre = num_process(zi, mu);
        }
        return Datum(new BooleanDatum(true));
    }
    Datum prim_more_or_equal(const std::vector<Datum>& args) {
        if (args.size() < 2) throw SchemeException::Evaluator_Error("参数不够");
        Datum pre = args[0];
        for (int i = 1; i < args.size(); i++) {
            long long zi, mu, Zi, Mu;
            chaifen(args[i], zi, mu);
            chaifen(pre, Zi, Mu);
            if (is_less(zi, mu, Zi, Mu)) return Datum(new BooleanDatum(false));
            pre = num_process(zi, mu);
        }
        return Datum(new BooleanDatum(true));
    }
    Datum prim_cons(const std::vector<Datum>& args) {
        if (args.size() != 2) throw SchemeException::Evaluator_Error("参数数量不对");
        return Datum(new PairDatum({args[0], args[1]}));
    }
    Datum prim_car(const std::vector<Datum>& args) {
        if (args.size() != 1) throw SchemeException::Evaluator_Error("参数数量不对");
        if (args[0].getType() != Datum_Type::D_Pair) throw SchemeException::Evaluator_Error("不是pair");
        return static_cast<const PairDatum&>(*args[0].base).value.first;
    }
    Datum prim_cdr(const std::vector<Datum>& args) {
        if (args.size() != 1) throw SchemeException::Evaluator_Error("参数数量不对");
        if (args[0].getType() != Datum_Type::D_Pair) throw SchemeException::Evaluator_Error("不是pair");
        return static_cast<const PairDatum&>(*args[0].base).value.second;
    }
    Datum prim_list(const std::vector<Datum>& args) {
        Datum result = NilAccessor::nil_datum();
        for (int i = args.size() - 1; i >= 0; i--) {
            result = Datum(new PairDatum({args[i], result}));
        }
        return result;
    }
    Datum prim_pair_ (const std::vector<Datum>& args) {
        if (args.size() != 1) throw SchemeException::Evaluator_Error("参数数量不对");
        bool result = args[0].getType() == Datum_Type::D_Pair;
        return Datum(new BooleanDatum(result));
    }
    Datum prim_null_(const std::vector<Datum>& args) {
        if (args.size() != 1) throw SchemeException::Evaluator_Error("参数数量不对");
        bool result = args[0].getType() == Datum_Type::D_NIL;
        return Datum(new BooleanDatum(result));
    }
    Datum prim_list_(const std::vector<Datum>& args) {
         if (args.size() != 1) throw SchemeException::Evaluator_Error("参数数量不对");
        Datum cur = args[0];
        while (cur.getType() == Datum_Type::D_Pair) {
            cur = static_cast<const PairDatum&>(*cur.base).value.second;
        }
        if (cur.getType() != Datum_Type::D_NIL) return Datum(new BooleanDatum(false));
        return Datum(new BooleanDatum(true));
    }
    Datum prim_boolean_(const std::vector<Datum>& args) {
        if (args.size() != 1) throw SchemeException::Evaluator_Error("参数数量不对");
        bool result = args[0].getType() == Datum_Type::D_Boolean;
        return Datum(new BooleanDatum(result));
    }
    Datum prim_number_(const std::vector<Datum>& args) {
        if (args.size() != 1) throw SchemeException::Evaluator_Error("参数数量不对");
        bool result = args[0].getType() == Datum_Type::D_Integer || args[0].getType() == Datum_Type::D_Rational;
        return Datum(new BooleanDatum(result));
    }
    Datum prim_symbol_(const std::vector<Datum>& args) {
        if (args.size() != 1) throw SchemeException::Evaluator_Error("参数数量不对");
        bool result = args[0].getType() == Datum_Type::D_Symbol;
        return Datum(new BooleanDatum(result));
    }
    Datum prim_not(const std::vector<Datum>& args) {
        if (args.size() != 1) throw SchemeException::Evaluator_Error("参数数量不对");
        bool result = args[0].getType() == Datum_Type::D_Boolean && static_cast<const BooleanDatum&>(*args[0].base).value == false;
        return Datum(new BooleanDatum(result));
    }
    Datum prim_eq_(const std::vector<Datum>& args) {
        if (args.size() != 2) throw SchemeException::Evaluator_Error("参数数量不对");
        if (args[0].getType() == Datum_Type::D_Integer && args[1].getType() == Datum_Type::D_Integer) {
            bool result = static_cast<const IntegerDatum&>(*args[0].base).value == static_cast<const IntegerDatum&>(*args[1].base).value;
            return Datum(new BooleanDatum(result));
        } else if (args[0].getType() == Datum_Type::D_Symbol && args[1].getType() == Datum_Type::D_Symbol) {
            bool result = static_cast<const SymbolDatum&>(*args[0].base).value == static_cast<const SymbolDatum&>(*args[1].base).value;
            return Datum(new BooleanDatum(result));
        } else if (args[0].getType() == Datum_Type::D_Boolean && args[1].getType() == Datum_Type::D_Boolean) {
            bool result = static_cast<const BooleanDatum&>(*args[0].base).value == static_cast<const BooleanDatum&>(*args[1].base).value;
            return Datum(new BooleanDatum(result));
        } else {
            bool result = args[0].base == args[1].base;
            return Datum(new BooleanDatum(result));
        }
    }
    bool value_is_equal(const Datum& a, const Datum& b) {
        if ((a.getType() == Datum_Type::D_Integer || a.getType() == Datum_Type::D_Rational) && 
            (b.getType() == Datum_Type::D_Integer || b.getType() == Datum_Type::D_Rational)) {
                long long zi, mu, Zi, Mu;
                chaifen(a, zi, mu);
                chaifen(b, Zi, Mu);
            return is_equal(zi, mu, Zi, Mu);
        } 
        if (a.getType() != b.getType()) return false;
        if (a.getType() == Datum_Type::D_Pair) {
            auto A = static_cast<const PairDatum&>(*a.base).value;
            auto B = static_cast<const PairDatum&>(*b.base).value;
            return value_is_equal(A.first, B.first) && value_is_equal(A.second, B.second);
        }
        if (a.getType() == Datum_Type::D_String) {
            return static_cast<const StringDatum&>(*a.base).value == static_cast<const StringDatum&>(*b.base).value;
        }
        if (a.getType() == Datum_Type::D_Character) {
            return static_cast<const CharacterDatum&>(*a.base).value == static_cast<const CharacterDatum&>(*b.base).value;
        }
        if (a.getType() == Datum_Type::D_Symbol) {
            return static_cast<const SymbolDatum&>(*a.base).value == static_cast<const SymbolDatum&>(*b.base).value;
        }
        if (a.getType() == Datum_Type::D_Boolean) {
            return static_cast<const BooleanDatum&>(*a.base).value == static_cast<const BooleanDatum&>(*b.base).value;
        }
        return a.base == b.base;
    }
    Datum prim_equal_(const std::vector<Datum>& args) {
        if (args.size() != 2) throw SchemeException::Evaluator_Error("参数数量不对");
        return Datum(new BooleanDatum(value_is_equal(args[0],args[1])));
    }
    Datum prim_write(const std::vector<Datum>& args) {
        if (args.size() != 1) throw SchemeException::Evaluator_Error("参数数量不对");
        args[0].base->write(std::cout);
        return Datum(new VoidDatum());
    } 
    Datum prim_newline(const std::vector<Datum>& args) {
        if (args.size() != 0) throw SchemeException::Evaluator_Error("参数数量不对");
        std::cout << '\n';
        return Datum(new VoidDatum());
    }
    Datum tailloop(Evaluator::EvalResult r) {
        while(std::holds_alternative<Evaluator::TailCall>(r.result)) {
            const Evaluator::TailCall& tc = std::get<Evaluator::TailCall>(r.result);
            if (tc.procedure.getType() != Datum_Utility::Datum_Type::D_Closure &&
                tc.procedure.getType() != Datum_Utility::Datum_Type::D_Primitive)
                throw SchemeException::Unexpected_Type("这不是过程");
            const auto& proc = static_cast<const Evaluator::ProcedureDatum&>(*tc.procedure.base);
            r = proc.apply(tc.arguments, *tc.environment);
        }
        return std::get<Datum>(r.result);
    }
}

namespace Evaluator {
    EvalResult::EvalResult(Datum value) : result(std::move(value)) {}
    EvalResult::EvalResult(TailCall call) : result(std::move(call)) {}
    EvalResult EvalResult::tail_call(Datum procedure, std::vector<Datum> arguments,
                                     std::shared_ptr<Env> environment)
    {
        return TailCall{std::move(procedure), std::move(arguments), std::move(environment)};
    }

    ProcedureDatum::ProcedureDatum(Datum_Type type) : DatumBase(type) {}
    void ProcedureDatum::write(std::ostream& output) const { output << "#<procedure>"; }

    PrimitiveProcedure::PrimitiveProcedure(
        std::string name, std::function<Datum(const std::vector<Datum>&)> function)
        : ProcedureDatum(Datum_Type::D_Primitive), name(std::move(name)),
          function(std::move(function)) {}
    EvalResult PrimitiveProcedure::apply(const std::vector<Datum>& args, Env& env) const
    {
        return function(args);
    }

    ClosureProcedure::ClosureProcedure(std::vector<std::string> parameters,
                                       std::optional<std::string> rest_parameter,
                                       std::vector<ASTNode> body,
                                       std::shared_ptr<Env> captured_environment)
        : ProcedureDatum(Datum_Type::D_Closure), parameters(std::move(parameters)),
          rest_parameter(std::move(rest_parameter)), body(std::move(body)),
          captured_environment(std::move(captured_environment)) {}
    EvalResult ClosureProcedure::apply(const std::vector<Datum>& args, Env& env) const
    {
        if (rest_parameter == std::nullopt && args.size() != parameters.size()) throw SchemeException::Evaluator_Error("参数不对");
        if (rest_parameter && args.size() < parameters.size()) throw SchemeException::Evaluator_Error("参数不对");
        auto frame = std::make_shared<Env>(captured_environment);
        for (int i = 0; i < parameters.size(); i++) {
            frame->add(args[i]);
        }
        if (rest_parameter) {
            Datum rest = NilAccessor::nil_datum();
            for (int i = args.size() - 1; i >= static_cast<int>(parameters.size()); i--) {
                rest = prim_cons({args[i], rest});
            }
            frame->add(rest);
        }
        for (int i = 0; i + 1 < body.size(); i++) Evaluator::evaluate(*body[i], *frame);
        return body[body.size() - 1]->eval(*frame, true);
    }
    Datum evaluate(const ASTNodeBase& node, Env& env, bool tail) 
    {
        auto result = node.eval(env, tail);
        return tailloop(result);
    }

    Datum apply(const Datum& f, const std::vector<Datum>& args, Env& env)
    {
        if (f.getType() != Datum_Utility::Datum_Type::D_Closure && 
            f.getType() != Datum_Utility::Datum_Type::D_Primitive)
            throw SchemeException::Unexpected_Type("这不是过程");
        const auto& proc = static_cast<const ProcedureDatum&>(*f.base);
        auto result = proc.apply(args, env);
        return tailloop(result); 
    }

    std::shared_ptr<Env> make_global_environment(CompileEnv& compile_env)
    {
        auto shelf = std::make_shared<Frame::Env>();
        compile_env.add("+");
        shelf->add(Datum(new PrimitiveProcedure("+", prim_add)));
        compile_env.add("-");
        shelf->add(Datum(new PrimitiveProcedure("-", prim_minus)));
        compile_env.add("*");
        shelf->add(Datum(new PrimitiveProcedure("*", prim_multi)));
        compile_env.add("/");
        shelf->add(Datum(new PrimitiveProcedure("/", prim_divi)));
        compile_env.add("=");
        shelf->add(Datum(new PrimitiveProcedure("=", prim_equal)));
        compile_env.add("<");
        shelf->add(Datum(new PrimitiveProcedure("<", prim_less)));
        compile_env.add(">");
        shelf->add(Datum(new PrimitiveProcedure(">", prim_more)));
        compile_env.add("<=");
        shelf->add(Datum(new PrimitiveProcedure("<=", prim_less_or_equal)));
        compile_env.add(">=");
        shelf->add(Datum(new PrimitiveProcedure(">=", prim_more_or_equal)));
        compile_env.add("cons");
        shelf->add(Datum(new PrimitiveProcedure("cons", prim_cons)));
        compile_env.add("car");
        shelf->add(Datum(new PrimitiveProcedure("car", prim_car)));
        compile_env.add("cdr");
        shelf->add(Datum(new PrimitiveProcedure("cdr", prim_cdr)));
        compile_env.add("list");
        shelf->add(Datum(new PrimitiveProcedure("list", prim_list)));
        compile_env.add("pair?");
        shelf->add(Datum(new PrimitiveProcedure("pair?", prim_pair_)));
        compile_env.add("null?");
        shelf->add(Datum(new PrimitiveProcedure("null?", prim_null_)));
        compile_env.add("list?");
        shelf->add(Datum(new PrimitiveProcedure("list?", prim_list_)));
        compile_env.add("not");
        shelf->add(Datum(new PrimitiveProcedure("not", prim_not)));
        compile_env.add("boolean?");
        shelf->add(Datum(new PrimitiveProcedure("boolean?", prim_boolean_)));
        compile_env.add("number?");
        shelf->add(Datum(new PrimitiveProcedure("number?", prim_number_)));
        compile_env.add("symbol?");
        shelf->add(Datum(new PrimitiveProcedure("symbol?", prim_symbol_)));
        compile_env.add("eq?");
        shelf->add(Datum(new PrimitiveProcedure("eq?", prim_eq_)));
        compile_env.add("equal?");
        shelf->add(Datum(new PrimitiveProcedure("equal?", prim_equal_)));
        compile_env.add("write");
        shelf->add(Datum(new PrimitiveProcedure("write", prim_write)));
        compile_env.add("newline");
        shelf->add(Datum(new PrimitiveProcedure("newline", prim_newline)));
        return shelf;
    }
}
