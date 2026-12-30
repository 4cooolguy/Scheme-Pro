#include "Analyzer.h"
#include "Exception.h"

#include <utility>
#include <algorithm>
using namespace Datum_Utility;
using enum Datum_Type;
namespace AST {
    ASTNode::ASTNode(ASTNodeBase* value) : root(value) {}
    ASTNode::ASTNode(std::shared_ptr<ASTNodeBase> value) : root(std::move(value)) {}
    ASTNodeBase* ASTNode::operator->() const { return root.get(); }
    ASTNodeBase& ASTNode::operator*() const { return *root; }
    ASTNodeBase* ASTNode::get() const { return root.get(); }
}
namespace {
    class LiteralNode : public AST::ASTNodeBase {
        public:
        Datum datum;
        explicit LiteralNode(Datum da) : datum(std::move(da)) {}
        Evaluator::EvalResult eval(Frame::Env& env, bool tail) const override {
            return Evaluator::EvalResult(datum);
        }
    };
    class VariableNode : public AST::ASTNodeBase {
        public:
        int depth, pos;
        explicit VariableNode(int de, int po) : depth(std::move(de)), pos(std::move(po)) {}
        Evaluator::EvalResult eval(Frame::Env& env, bool tail) const override {
            return env.get(depth, pos);
        }
    };
    class QuoteNode : public AST::ASTNodeBase {
        public:
        Datum datum;
        explicit QuoteNode(Datum da) : datum(std::move(da)) {}
        Evaluator::EvalResult eval(Frame::Env& env, bool tail) const override {
            return Evaluator::EvalResult(datum);
        }
    };
    class CallNode : public AST::ASTNodeBase {
        public:
        AST::ASTNode func;
        std::vector<AST::ASTNode> paras;
        explicit CallNode(AST::ASTNode f, std::vector<AST::ASTNode> p) : func(std::move(f)), paras(std::move(p)) {}
        Evaluator::EvalResult eval(Frame::Env& env, bool tail) const override {
            Datum f = Evaluator::evaluate(*func, env);
            std::vector<Datum> args;
            for (int i = 0; i < paras.size(); i++) 
                args.push_back(Evaluator::evaluate(*paras[i], env));
            if (tail == false)
            return Evaluator::apply(f, args, env);
            else 
            return Evaluator::EvalResult::tail_call(f, args, env.shared_from_this());
        }
    };
    class IfNode : public AST::ASTNodeBase {
        public: 
        AST::ASTNode text, yes;
        std::optional<AST::ASTNode> no;
        explicit IfNode(AST::ASTNode t, AST::ASTNode y, std::optional<AST::ASTNode> n) : text(std::move(t)), yes(std::move(y)), no(std::move(n)) {}
        Evaluator::EvalResult eval(Frame::Env& env, bool tail) const override {
            Datum opt = Evaluator::evaluate(*text, env);
            if (opt.getType() == D_Boolean && static_cast<const BooleanDatum&>(*opt.base).value == false) {
                if (no.has_value()) return (*no)->eval(env, tail);
                else return Evaluator::EvalResult(Datum(new VoidDatum));
            } else {
                return yes->eval(env, tail);
            }
        }
    };
    class BeginNode : public AST::ASTNodeBase {
        public:
        std::vector<AST::ASTNode> asts;
        explicit BeginNode(std::vector<AST::ASTNode> a) : asts(std::move(a)) {}
        Evaluator::EvalResult eval(Frame::Env& env, bool tail) const override {
            for (int i = 0 ; i + 1 < asts.size(); i++) {
                Evaluator::evaluate(*asts[i], env);
            }
            return asts.back()->eval(env, tail);
        }
    };
    class SetNode : public AST::ASTNodeBase {
        public:
        int depth, pos;
        AST::ASTNode value;
        explicit SetNode(int d, int p, AST::ASTNode v) : depth(std::move(d)), pos(std::move(p)), value(std::move(v)) {}
        Evaluator::EvalResult eval(Frame::Env& env, bool tail) const override {
            Datum v = Evaluator::evaluate(*value, env);
            env.set(depth, pos, v);
            return Evaluator::EvalResult(Datum(new VoidDatum));
        }
    };
    class DefineNode : public AST::ASTNodeBase {
        public:
        int pos;
        AST::ASTNode value;
        explicit DefineNode(int p, AST::ASTNode v) : pos(std::move(p)), value(std::move(v)) {}
        Evaluator::EvalResult eval(Frame::Env& env, bool tail) const override {            
            env.add(Datum(new VoidDatum));            
            Datum v = Evaluator::evaluate(*value, env);            
            env.set(0, pos, v);            
            return Evaluator::EvalResult(Datum(new VoidDatum));        
        }
    };
    class LambdaNode : public AST::ASTNodeBase {
        public:
        std::vector<std::string> fixed;
        std::optional<std::string> rest;
        std::vector<AST::ASTNode> bodys;
        explicit LambdaNode(std::vector<std::string> f, std::optional<std::string> r, std::vector<AST::ASTNode> b) : 
            fixed(std::move(f)), rest(std::move(r)), bodys(std::move(b)) {}
        Evaluator::EvalResult eval(Frame::Env& env, bool tail) const override {
            return Evaluator::EvalResult(Datum(new Evaluator::ClosureProcedure(fixed, rest, bodys, env.shared_from_this())));
        }
    };
    std::vector<Datum> divide_list(Datum datum) {
        std::vector<Datum> datums;
        while(datum.getType() == ::D_Pair) {
            const auto pair = static_cast<const PairDatum&>(*datum.base);
            datums.push_back(pair.value.first);
            datum = pair.value.second;
        }
        if (datum.getType() != ::D_NIL) throw SchemeException::Incorrect_Form("不是pair");
        return datums;
    }
    bool is_function(Datum datum, std::string s) {
        return datum.getType() == ::D_Symbol && static_cast<const SymbolDatum&>(*datum.base).value == s;
    }
    void table_analysis(Datum cur, std::vector<std::string>& fixed, std::optional<std::string>& rest) {
        while (cur.getType() == D_Pair) {
            const auto pair = static_cast<const PairDatum&>(*cur.base);
            if (pair.value.first.getType() != D_Symbol) throw SchemeException::Incorrect_Form("不是变量");
            fixed.push_back(static_cast<const SymbolDatum&>(*pair.value.first.base).value);
            cur = pair.value.second;
        }
        if (cur.getType() != D_NIL) {
            if (cur.getType() != D_Symbol) throw SchemeException::Incorrect_Form("不是变量");
            rest = static_cast<const SymbolDatum&>(*cur.base).value;
        }
    }
}
namespace Analyzer {
    AST::ASTNode analyze(const Datum& datum, Frame::CompileEnv& environment)
    {
        switch (datum.getType()) {
            case ::D_Boolean: case D_Character:
            case D_Integer: case D_Rational:
            case D_String: 
                return AST::ASTNode(new LiteralNode(datum));
            case D_Symbol: {
                const auto& symbol = static_cast<const SymbolDatum&>(*datum.base);
                auto [depth, pos] = environment.resolve(symbol.value);
                if (depth < 0) throw SchemeException::Analyzer_Error("这符号没有呀？");
                return AST::ASTNode(new VariableNode(depth, pos));
            }
            case D_Pair: {
                std::vector<Datum> datums = divide_list(datum);
                if (is_function(datums[0], "quote")) {
                    if (datums.size() == 2) return AST::ASTNode(new QuoteNode(datums[1]));
                    throw SchemeException::Incorrect_Form("quote格式错误");
                } else if (is_function(datums[0], "if")) {
                    if (datums.size() != 3 && datums.size() != 4) throw SchemeException::Incorrect_Form("if格式错误");
                    auto func = analyze(datums[1], environment);
                    auto yes = analyze(datums[2], environment);
                    if (datums.size() == 4) {
                        auto no = analyze(datums[3], environment);
                        return AST::ASTNode(new IfNode(func, yes, no));
                    }
                    else return AST::ASTNode(new IfNode(func, yes, std::nullopt));
                } else if (is_function(datums[0], "begin")) {
                    if (datums.size() == 1) throw SchemeException::Incorrect_Form("begin格式错误");
                    std::vector<AST::ASTNode> asts;
                    for (int i = 1; i < datums.size(); i++) asts.push_back(analyze(datums[i], environment));
                    return AST::ASTNode(new BeginNode(asts));
                } else if (is_function(datums[0], "set!")) {
                    if (datums.size() != 3) throw SchemeException::Incorrect_Form("set!格式错误");
                    if (datums[1].getType() != D_Symbol) throw SchemeException::Incorrect_Form("set!设置的不是符号");
                    auto name = static_cast<const SymbolDatum&>(*datums[1].base).value;
                    auto [depth, pos] = environment.resolve(name);
                    if (depth < 0) throw SchemeException::Analyzer_Error("根本没有这样的变量");
                    return AST::ASTNode(new SetNode(depth, pos, analyze(datums[2], environment)));
                } else if (is_function(datums[0], "define")) {
                    if (!environment.is_global()) throw SchemeException::Incorrect_Form("设置环境不是顶层");
                    if (datums.size() < 3) throw SchemeException::Incorrect_Form("define变量不够");
                    if (datums[1].getType() == D_Symbol) {
                        if (datums.size() != 3) throw SchemeException::Incorrect_Form("define格式错误");
                        auto name = static_cast<const SymbolDatum&>(*datums[1].base).value;
                        if (environment.resolve(name).first >= 0) throw SchemeException::Double_Definition("设置重复");
                        auto pos = environment.add(name).second;
                        try {
                            AST::ASTNode value = analyze(datums[2], environment);
                            return AST::ASTNode(new DefineNode(pos, value));
                        } catch (...) {
                            environment.remove_last();
                            throw;
                        }
                    } else if (datums[1].getType() == D_Pair) {
                        if (datums.size() < 3) throw SchemeException::Incorrect_Form("define格式错误");
                        auto pair = static_cast<const PairDatum&>(*datums[1].base).value;
                        if (pair.first.getType() != D_Symbol) throw SchemeException::Incorrect_Form("不是参数");
                        auto name = static_cast<const SymbolDatum&>(*pair.first.base).value;
                        if (environment.resolve(name).first >= 0) throw SchemeException::Double_Definition("设置重复");
                        auto pos = environment.add(name).second;
                        try {
                            std::vector<std::string> fixed;
                            std::optional<std::string> rest;
                            std::vector<AST::ASTNode> bodys;
                            table_analysis(pair.second, fixed, rest);
                            std::vector<std::string> names = fixed;
                            if (rest.has_value()) names.push_back(*rest);
                            Frame::CompileEnv childenv(&environment, names);
                            sort (names.begin(), names.end());
                            for (int i = 0; i + 1 < names.size(); i++) 
                                if (names[i] == names[i + 1]) throw SchemeException::Incorrect_Form("参数重名了");
                            for (int i = 2; i < datums.size(); i++) bodys.push_back(analyze(datums[i], childenv));
                            return AST::ASTNode(new DefineNode(pos, AST::ASTNode(new LambdaNode(fixed, rest, bodys))));
                        } catch (...) {
                            environment.remove_last();
                            throw;
                        }
                    } else {
                        throw SchemeException::Incorrect_Form("define设置的参数不对");
                    }
                } else if (is_function(datums[0], "lambda")) {
                    if (datums.size() < 3) throw SchemeException::Incorrect_Form("lambda格式错误");
                    if (datums[1].getType() != D_Symbol && datums[1].getType() != D_NIL && datums[1].getType() != D_Pair)
                        throw SchemeException::Incorrect_Form("lambda设置的不是符号、空参、pair");
                    std::vector<std::string> fixed;
                    std::optional<std::string> rest;
                    std::vector<AST::ASTNode> bodys;
                    table_analysis(datums[1], fixed, rest);
                    std::vector<std::string> names = fixed;
                    if (rest.has_value()) names.push_back(*rest);
                    Frame::CompileEnv childenv(&environment, names);
                    sort (names.begin(), names.end());
                    for (int i = 0; i + 1 < names.size(); i++) 
                        if (names[i] == names[i + 1]) throw SchemeException::Incorrect_Form("参数重名了");
                    for (int i = 2; i < datums.size(); i++) bodys.push_back(analyze(datums[i], childenv));
                    return AST::ASTNode(new LambdaNode(fixed, rest, bodys));
                } else {
                    std::vector<AST::ASTNode> paras;
                    for (int i = 1; i < datums.size(); i++) {
                        paras.push_back(analyze(datums[i], environment));
                    }
                    AST::ASTNode func = analyze(datums[0], environment);
                    return AST::ASTNode(new CallNode(func, paras));
                }
            }
            default: throw SchemeException::Incorrect_Form("这是啥东西？");
        }
    }
}
