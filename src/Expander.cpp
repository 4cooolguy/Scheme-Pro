#include "Expander.h"
#include "Exception.h"
#include <map>
#include <algorithm>
namespace Expander
{
    using namespace Datum_Utility;
    using enum Datum_Type;
    struct Expander::Impl
    {
        struct Macro
        {
            std::vector<std::string> literals;
            std::vector<std::pair<Datum, Datum>> rules;
        };
        int tmp_counter = 0;
        std::map<std::string, Macro> macros;
        std::vector<std::pair<std::string, std::string>> aliases;

        bool is_first = true;
        Macro datum_to_macro(const Datum &datum)
        {
            Macro macro;
            if (datum.getType() != D_Pair)
                throw SchemeException::Expander_Error("宏格式不对");
            if (car(datum).getType() != D_Symbol || static_cast<const SymbolDatum &>(*(car(datum).base)).value != "syntax-rules")
                throw SchemeException::Expander_Error("宏格式不对");
            auto b = car(cdr(datum));
            while (b.getType() == D_Pair)
            {
                if (car(b).getType() != D_Symbol)
                    throw SchemeException::Expander_Error("宏里面有脏东西");
                macro.literals.push_back(static_cast<const SymbolDatum &>(*car(b).base).value);
                b = cdr(b);
            }
            if (b.getType() != D_NIL)
                throw SchemeException::Expander_Error("宏里面有脏东西");
            auto list = cdr(cdr(datum));
            while (list.getType() == D_Pair)
            {
                auto r = car(list);
                if (r.getType() != D_Pair || cdr(r).getType() != D_Pair || cdr(cdr(r)).getType() != D_NIL)
                    throw SchemeException::Expander_Error("宏格式不对");
                macro.rules.push_back({car(r), car(cdr(r))});
                list = cdr(list);
            }
            if (list.getType() != D_NIL)
                throw SchemeException::Expander_Error("宏里面有脏东西");
            return macro;
        }
        bool is_banned(const std::string name)
        {
            return name == "quote" || name == "if" ||
                   name == "begin" || name == "set!" ||
                   name == "define" || name == "lambda" ||
                   name == "let" || name == "letrec" ||
                   name == "and" || name == "or" ||
                   name == "cond" || name == "else" ||
                   name == "=>" || name == "define-syntax" ||
                   name == "syntax-rules" || macros.count(name);
        }
        void sumV(const Datum &model, const Macro &macro, std::vector<std::string> &Vs)
        {
            if (model.getType() == D_Symbol)
            {
                auto name = static_cast<const SymbolDatum &>(*model.base).value;
                if (name != "..." && name != "_" &&
                    !std::count(macro.literals.begin(), macro.literals.end(), name))
                    Vs.push_back(name);
                return;
            }
            if (model.getType() == D_Pair)
            {
                sumV(car(model), macro, Vs);
                sumV(cdr(model), macro, Vs);
            }
        }
        bool match(const Datum &a, const Datum &b, const Macro &macro, std::map<std::string, Datum> &env)
        {
            if (a.getType() == D_Symbol)
            {
                auto name = static_cast<const SymbolDatum &>(*a.base).value;
                if (name == "_")
                    return true;
                if (std::count(macro.literals.begin(), macro.literals.end(), name))
                {
                    return b.getType() == D_Symbol && name == static_cast<const SymbolDatum &>(*b.base).value;
                }
                env.insert_or_assign(name, b);
                return true;
            }
            if (a.getType() == D_NIL)
                return b.getType() == D_NIL;
            if (a.getType() == D_Pair)
            {
                auto rest = cdr(a);
                if (rest.getType() == D_Pair && car(rest).getType() == D_Symbol &&
                    static_cast<const SymbolDatum &>(*car(rest).base).value == "...")
                {
                    auto model = car(a);
                    auto tail = cdr(rest);
                    std::vector<std::string> Vs;
                    sumV(model, macro, Vs);
                    std::map<std::string, std::vector<Datum>> collected;
                    auto cur = b;
                    while (cur.getType() == D_Pair)
                    {
                        std::map<std::string, Datum> single;
                        if (!match(model, car(cur), macro, single))
                            return false;
                        for (const auto &kv : single)
                            collected[kv.first].push_back(kv.second);
                        cur = cdr(cur);
                    }
                    for (const auto &name : Vs)
                        env.insert_or_assign(name, make_list(collected[name]));
                    return match(tail, cur, macro, env);
                }
                if (b.getType() != D_Pair)
                    return false;
                return match(car(a), car(b), macro, env) && match(cdr(a), cdr(b), macro, env);
            }
            return false;
        }
        Datum make_list(const std::vector<Datum> &args)
        {
            auto result = NilAccessor::nil_datum();
            for (int i = args.size() - 1; i >= 0; i--)
                result = Datum(new PairDatum({args[i], result}));
            return result;
        }
        Datum car(const Datum &datum)
        {
            return static_cast<const PairDatum &>(*datum.base).value.first;
        }
        Datum cdr(const Datum &datum)
        {
            return static_cast<const PairDatum &>(*datum.base).value.second;
        }
        Datum expand_let(const Datum &datum)
        {
            auto cur = car(datum);
            std::vector<Datum> names, inits;
            while (cur.getType() == D_Pair)
            {
                auto pair = car(cur);
                if (pair.getType() != D_Pair)
                    throw SchemeException::Expander_Error("不符合let格式");
                auto name = car(pair);
                if (name.getType() != D_Symbol)
                    throw SchemeException::Expander_Error("不符合let格式");
                auto rest = cdr(pair);
                if (rest.getType() != D_Pair || cdr(rest).getType() != D_NIL)
                    throw SchemeException::Expander_Error("不符合let格式");
                names.push_back(name);
                inits.push_back(expand(car(rest)));
                cur = cdr(cur);
            }
            if (cur.getType() != D_NIL)
                throw SchemeException::Expander_Error("不符合let格式");

            auto body = cdr(datum);
            if (body.getType() != D_Pair)
                throw SchemeException::Expander_Error("let 缺少 body");
            std::vector<Datum> lam;
            lam.push_back(Datum(new SymbolDatum("lambda")));
            lam.push_back(make_list(names));
            for (auto b = body; b.getType() == D_Pair; b = cdr(b))
                lam.push_back(expand(car(b)));
            auto lambda_form = make_list(lam);
            return Datum(new PairDatum({lambda_form, make_list(inits)}));
        }
        Datum expand_letrec(const Datum &datum)
        {
            auto cur = car(datum);
            std::vector<Datum> names, inits;
            while (cur.getType() == D_Pair)
            {
                auto pair = car(cur);
                if (pair.getType() != D_Pair)
                    throw SchemeException::Expander_Error("不符合let格式");
                auto name = car(pair);
                if (name.getType() != D_Symbol)
                    throw SchemeException::Expander_Error("不符合let格式");
                auto rest = cdr(pair);
                if (rest.getType() != D_Pair || cdr(rest).getType() != D_NIL)
                    throw SchemeException::Expander_Error("不符合let格式");
                names.push_back(name);
                inits.push_back(expand(car(rest)));
                cur = cdr(cur);
            }
            if (cur.getType() != D_NIL)
                throw SchemeException::Expander_Error("不符合let格式");
            auto body = cdr(datum);
            if (body.getType() != D_Pair)
                throw SchemeException::Expander_Error("let 缺少 body");
            std::vector<Datum> placeholders;
            for (const auto &name : names)
                placeholders.push_back(make_list({name, Datum(new BooleanDatum(false))}));
            std::vector<Datum> form;
            form.push_back(Datum(new SymbolDatum("let")));
            form.push_back(make_list(placeholders)); // 先用#f占位
            for (int i = 0; i < names.size(); i++)
                form.push_back(make_list({Datum(new SymbolDatum("set!")), names[i], inits[i]})); // 把set!弄好
            for (auto b = body; b.getType() == D_Pair; b = cdr(b))
                form.push_back(car(b));
            return expand(make_list(form)); // 再丢给let继续expand
        }
        Datum expand_cond(const Datum &datum)
        {
            if (datum.getType() == D_NIL)
            {
                return make_list({
                    Datum(new SymbolDatum("if")),
                    Datum(new BooleanDatum(false)),
                    Datum(new BooleanDatum(false)),
                });
            }
            auto clause = car(datum);
            auto rest = cdr(datum);
            if (clause.getType() != D_Pair)
                throw SchemeException::Expander_Error("不符合cond格式");
            auto jud = car(clause);
            auto body = cdr(clause);

            if (jud.getType() == D_Symbol &&
                static_cast<const SymbolDatum &>(*jud.base).value == "else")
            {
                if (rest.getType() != D_NIL)
                    throw SchemeException::Expander_Error("else必最后一个");
                if (body.getType() != D_Pair)
                    throw SchemeException::Expander_Error("else格式不对");
                std::vector<Datum> form;
                form.push_back(Datum(new SymbolDatum("begin")));
                for (auto b = body; b.getType() == D_Pair; b = cdr(b))
                    form.push_back(expand(car(b)));
                return make_list(form);
            }
            else if (body.getType() == D_NIL)
            {
                auto tmp = Datum(new SymbolDatum("tmp " + std::to_string(++tmp_counter)));
                auto binding = make_list({tmp, expand(jud)});
                auto if_form = make_list({
                    Datum(new SymbolDatum("if")),
                    tmp,
                    tmp,
                    expand_cond(rest),
                });
                auto let_form = make_list({
                    Datum(new SymbolDatum("let")),
                    make_list({binding}),
                    if_form,
                });
                return expand(let_form);
            }
            else if (car(body).getType() == D_Symbol &&
                     static_cast<const SymbolDatum &>(*car(body).base).value == "=>")
            {
                auto proc = cdr(body);
                if (proc.getType() != D_Pair ||
                    cdr(proc).getType() != D_NIL)
                    throw SchemeException::Expander_Error("=>有且只有一个表达式");
                auto tmp = Datum(new SymbolDatum("tmp " + std::to_string(++tmp_counter)));
                auto binding = make_list({tmp, expand(jud)}); //
                auto if_form = make_list({
                    Datum(new SymbolDatum("if")),
                    tmp,
                    make_list({expand(car(proc)), tmp}),
                    expand_cond(rest),
                });
                auto let_form = make_list({
                    Datum(new SymbolDatum("let")),
                    make_list({binding}),
                    if_form,
                });
                return expand(let_form);
            }
            else
            {
                std::vector<Datum> begin_form;
                begin_form.push_back(Datum(new SymbolDatum("begin")));
                for (auto b = body; b.getType() == D_Pair; b = cdr(b))
                    begin_form.push_back(expand(car(b)));
                auto if_form = make_list({
                    Datum(new SymbolDatum("if")),
                    expand(jud),
                    make_list(begin_form),
                    expand_cond(rest),
                });
                return if_form;
            }
        }
        Datum expand_and(const Datum &datum)
        {
            if (datum.getType() == D_NIL)
                return Datum(new BooleanDatum(true));
            auto first = car(datum);
            auto rest = cdr(datum);
            if (rest.getType() == D_NIL)
                return expand(first);
            std::vector<Datum> form;
            form.push_back(Datum(new SymbolDatum("if")));
            form.push_back(expand(first));
            form.push_back(expand_and(rest));
            form.push_back(Datum(new BooleanDatum(false)));
            return make_list(form);
        }
        Datum expand_or(const Datum &datum)
        {
            if (datum.getType() == D_NIL)
                return Datum(new BooleanDatum(false));
            auto first = car(datum);
            auto rest = cdr(datum);
            if (rest.getType() == D_NIL)
                return expand(first);

            auto tmp = Datum(new SymbolDatum("tmp " + std::to_string(++tmp_counter)));
            auto binding = make_list({tmp, expand(first)});
            auto if_form = make_list({
                Datum(new SymbolDatum("if")),
                tmp,
                tmp,
                expand_or(rest),
            });
            auto let_form = make_list({
                Datum(new SymbolDatum("let")),
                make_list({binding}),
                if_form,
            });
            return expand(let_form);
        }
        void sumV_env(const Datum &model, const std::map<std::string, Datum> &env, std::vector<std::string> &Vs)
        {
            if (model.getType() == D_Symbol)
            {
                auto name = static_cast<const SymbolDatum &>(*model.base).value;
                if (env.count(name)) Vs.push_back(name);
                return;
            }
            if (model.getType() == D_Pair)
            {
                sumV_env(car(model), env, Vs);
                sumV_env(cdr(model), env, Vs);
            }
        }
        Datum build(const Datum &datum, const std::map<std::string, Datum> &env, std::map<std::string, std::string> &renamed, bool quoted)
        {
            if (datum.getType() == D_Symbol)
            {
                auto name = static_cast<const SymbolDatum &>(*datum.base).value;
                if (env.count(name))
                    return env.at(name);
                if (quoted) 
                    return datum;
                if (is_banned(name))
                    return datum;
                if (!renamed.count(name))
                {
                    std::string rename = name + " " + std::to_string(++tmp_counter);
                    aliases.push_back({rename, name});
                    renamed.insert_or_assign(name, rename);
                    return Datum(new SymbolDatum(rename));
                }
                return Datum(new SymbolDatum(renamed.at(name)));
            }
            if (datum.getType() == D_Pair)
            {
                auto rest = cdr(datum);
                auto head = car(datum);
                if (!quoted && head.getType() == D_Symbol &&
                    static_cast<const SymbolDatum &>(*head.base).value == "quote" && !env.count("quote"))
                    return Datum(new PairDatum({head, build(cdr(datum), env, renamed, true)}));

                if (rest.getType() == D_Pair && car(rest).getType() == D_Symbol &&
                    static_cast<const SymbolDatum &>(*car(rest).base).value == "...")
                {
                    auto model = car(datum);
                    auto tail = cdr(rest);
                    std::vector<std::string> Vs;
                    sumV_env(model, env, Vs);
                    int sum = 0;
                    for (auto c = env.at(Vs[0]); c.getType() == D_Pair; c = cdr(c)) sum++;
                    std::vector<Datum> pieces;
                    for (int i = 0 ; i < sum; i++) 
                    {
                        std::map<std::string, Datum> subenv = env;
                        for (const auto &v : Vs) 
                        {
                            auto c = env.at(v);
                            for (int k = 0; k < i; k++) c = cdr(c);
                            subenv.insert_or_assign(v, car(c));
                        }
                        pieces.push_back(build(model, subenv, renamed, quoted));
                    }
                    auto result = build (tail, env, renamed, quoted);
                    for (int i = pieces.size() - 1; i >= 0; i--)
                        result = Datum(new PairDatum({pieces[i], result}));
                    return result;
                }    
                return Datum(new PairDatum({build(car(datum), env, renamed,quoted), build(cdr(datum), env, renamed, quoted)}));
            }
            return datum;
        }
        Datum expand_macro(const Datum &datum)
        {
            auto macro = macros.at(static_cast<const SymbolDatum &>(*car(datum).base).value);
            for (const auto &r : macro.rules)
            {
                std::map<std::string, Datum> env;
                std::map<std::string, std::string> renamed;
                if (match(cdr(r.first), cdr(datum), macro, env))
                    return expand(build(r.second, env, renamed, false));
            }
            throw SchemeException::Expander_Error("没有合适hi的宏匹配（");
        }
        Datum expand(const Datum &datum)
        {
            if (datum.getType() != D_Pair)
                return datum;
            const auto &Car = car(datum);
            const auto &Cdr = cdr(datum);
            if (Car.getType() == D_Symbol && static_cast<const SymbolDatum &>(*Car.base).value == "quote")
                return datum;
            if (Car.getType() == D_Symbol)
            {
                auto head = static_cast<const SymbolDatum &>(*Car.base).value;
                if (head == "let")
                {
                    return expand_let(Cdr);
                }
                if (head == "letrec")
                {
                    return expand_letrec(Cdr);
                }
                if (head == "cond")
                {
                    return expand_cond(Cdr);
                }
                if (head == "and")
                {
                    return expand_and(Cdr);
                }
                if (head == "or")
                {
                    return expand_or(Cdr);
                }
                if (macros.count(head))
                {
                    return expand_macro(datum);
                }
            }
            Datum ncar = expand(Car);
            Datum ncdr = expand(Cdr);
            return Datum(new PairDatum({ncar, ncdr}));
        }
    };

    Expander::Expander() : impl_(std::make_unique<Impl>()) {}
    Expander::~Expander() = default;
    Expander::Expander(Expander &&) noexcept = default;
    Expander &Expander::operator=(Expander &&) noexcept = default;

    std::optional<Datum>
    Expander::expand_top_level(const Datum &datum)
    {
        if (datum.getType() == D_Pair)
        {
            auto head = impl_->car(datum);
            if (head.getType() == D_Symbol &&
                static_cast<const SymbolDatum &>(*head.base).value == "define-syntax")
            {
                if (!impl_->is_first)
                    throw SchemeException::Expander_Error("宏要在所有普通表达式前面");
                auto body = impl_->cdr(datum);
                if (body.getType() != D_Pair)
                    throw SchemeException::Expander_Error("宏格式不对");
                auto name = impl_->car(body);
                if (name.getType() != D_Symbol)
                    throw SchemeException::Expander_Error("宏格式不对");
                auto rule = impl_->cdr(body);
                if (rule.getType() != D_Pair || impl_->cdr(rule).getType() != D_NIL)
                    throw SchemeException::Expander_Error("宏格式不对");
                impl_->macros.insert_or_assign(static_cast<const SymbolDatum &>(*name.base).value,
                                               impl_->datum_to_macro(impl_->car(rule)));
                return std::nullopt;
            }
        }
        impl_->is_first = false;
        return impl_->expand(datum);
    }

    void Expander::register_aliases(Frame::CompileEnv &env) const
    {
        for (const auto &a : impl_->aliases)
            env.add_alias(a.first, a.second);
    }
}
