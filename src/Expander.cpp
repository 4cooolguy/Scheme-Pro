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
            if (cdr(datum).getType() != D_Pair)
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
        bool datum_equal(const Datum &a, const Datum &b)
        {
            if (a.getType() != b.getType())
                return false;
            switch (a.getType())
            {
            case D_NIL:
                return true;
            case D_Boolean:
                return static_cast<const BooleanDatum &>(*a.base).value == static_cast<const BooleanDatum &>(*b.base).value;
            case D_Integer:
                return static_cast<const IntegerDatum &>(*a.base).value == static_cast<const IntegerDatum &>(*b.base).value;
            case D_Rational:
                return static_cast<const RationalNumberDatum &>(*a.base).value == static_cast<const RationalNumberDatum &>(*b.base).value;
            case D_Character:
                return static_cast<const CharacterDatum &>(*a.base).value == static_cast<const CharacterDatum &>(*b.base).value;
            case D_String:
                return static_cast<const StringDatum &>(*a.base).value == static_cast<const StringDatum &>(*b.base).value;
            case D_Symbol:
                return static_cast<const SymbolDatum &>(*a.base).value == static_cast<const SymbolDatum &>(*b.base).value;
            case D_Pair:
                return datum_equal(car(a), car(b)) && datum_equal(cdr(a), cdr(b));
            default:
                return a.base == b.base;
            }
        }
        void pattern_depths(const Datum &pat, const Macro &macro, int depth, std::map<std::string, int> &ell)
        {
            if (pat.getType() == D_Symbol)
            {
                auto name = static_cast<const SymbolDatum &>(*pat.base).value;
                if (name == "..." || name == "_" ||
                    std::count(macro.literals.begin(), macro.literals.end(), name))
                    return;
                ell.insert_or_assign(name, depth);
                return;
            }
            if (pat.getType() == D_Pair)
            {
                auto rest = cdr(pat);
                if (rest.getType() == D_Pair && car(rest).getType() == D_Symbol &&
                    static_cast<const SymbolDatum &>(*car(rest).base).value == "...")
                {
                    pattern_depths(car(pat), macro, depth + 1, ell);
                    pattern_depths(cdr(rest), macro, depth, ell);
                    return;
                }
                pattern_depths(car(pat), macro, depth, ell);
                pattern_depths(cdr(pat), macro, depth, ell);
            }
        }
        void collect_vars(const Datum &model, const std::map<std::string, int> &ell, std::vector<std::string> &Vs)
        {
            if (model.getType() == D_Symbol)
            {
                auto name = static_cast<const SymbolDatum &>(*model.base).value;
                if (ell.count(name))
                    Vs.push_back(name);
                return;
            }
            if (model.getType() == D_Pair)
            {
                collect_vars(car(model), ell, Vs);
                collect_vars(cdr(model), ell, Vs);
            }
        }
        void check_template(const Datum &tpl, const std::map<std::string, int> &ell, int level)
        {
            if (tpl.getType() == D_Symbol)
            {
                auto name = static_cast<const SymbolDatum &>(*tpl.base).value;
                auto it = ell.find(name);
                if (it != ell.end() && it->second != level)
                    throw SchemeException::Expander_Error("省略号深度不匹配");
                return;
            }
            if (tpl.getType() != D_Pair)
                return;
            auto rest = cdr(tpl);
            int k = 0;
            while (rest.getType() == D_Pair && car(rest).getType() == D_Symbol &&
                   static_cast<const SymbolDatum &>(*car(rest).base).value == "...")
            {
                k++;
                rest = cdr(rest);
            }
            if (k > 0)
            {
                std::vector<std::string> Vs;
                collect_vars(car(tpl), ell, Vs);
                if (Vs.empty())
                    throw SchemeException::Expander_Error("省略号前没有模式变量");
                check_template(car(tpl), ell, level + k);
                check_template(rest, ell, level);
                return;
            }
            check_template(car(tpl), ell, level);
            check_template(cdr(tpl), ell, level);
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
                auto it = env.find(name);
                if (it != env.end())
                    return datum_equal(it->second, b);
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
                    std::vector<Datum> elems;
                    auto cur = b;
                    while (cur.getType() == D_Pair)
                    {
                        elems.push_back(car(cur));
                        cur = cdr(cur);
                    }
                    for (int k = static_cast<int>(elems.size()); k >= 0; k--)
                    {
                        std::map<std::string, std::vector<Datum>> collected;
                        bool ok = true;
                        for (int i = 0; i < k && ok; i++)
                        {
                            std::map<std::string, Datum> single;
                            if (!match(model, elems[i], macro, single))
                                ok = false;
                            else
                                for (const auto &kv : single)
                                    collected[kv.first].push_back(kv.second);
                        }
                        if (!ok)
                            continue;
                        auto saved = env;
                        for (const auto &name : Vs)
                            env.insert_or_assign(name, make_list(collected[name]));
                        Datum remaining = cur;
                        for (int i = static_cast<int>(elems.size()) - 1; i >= k; i--)
                            remaining = Datum(new PairDatum({elems[i], remaining}));
                        if (match(tail, remaining, macro, env))
                            return true;
                        env = saved;
                    }
                    return false;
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
            if (datum.getType() != D_Pair)
                throw SchemeException::Expander_Error("不符合let格式");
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
            auto b = body;
            for (; b.getType() == D_Pair; b = cdr(b))
                lam.push_back(expand(car(b)));
            if (b.getType() != D_NIL)
                throw SchemeException::Expander_Error("不符合let格式");
            auto lambda_form = make_list(lam);
            return Datum(new PairDatum({lambda_form, make_list(inits)}));
        }
        Datum expand_letrec(const Datum &datum)
        {
            if (datum.getType() != D_Pair)
                throw SchemeException::Expander_Error("不符合let格式");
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
            auto b = body;
            for (; b.getType() == D_Pair; b = cdr(b))
                form.push_back(car(b));
            if (b.getType() != D_NIL)
                throw SchemeException::Expander_Error("不符合let格式");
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
            if (datum.getType() != D_Pair)
                throw SchemeException::Expander_Error("不符合cond格式");
            auto clause = car(datum);
            auto rest = cdr(datum);
            if (clause.getType() != D_Pair)
                throw SchemeException::Expander_Error("不符合cond格式");
            auto jud = car(clause);
            auto body = cdr(clause);
            if (body.getType() != D_NIL && body.getType() != D_Pair)
                throw SchemeException::Expander_Error("不符合cond格式");

            if (jud.getType() == D_Symbol &&
                static_cast<const SymbolDatum &>(*jud.base).value == "else")
            {
                if (rest.getType() != D_NIL)
                    throw SchemeException::Expander_Error("else必最后一个");
                if (body.getType() != D_Pair)
                    throw SchemeException::Expander_Error("else格式不对");
                std::vector<Datum> form;
                form.push_back(Datum(new SymbolDatum("begin")));
                auto b = body;
                for (; b.getType() == D_Pair; b = cdr(b))
                    form.push_back(expand(car(b)));
                if (b.getType() != D_NIL)
                    throw SchemeException::Expander_Error("不符合cond格式");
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
                auto b = body;
                for (; b.getType() == D_Pair; b = cdr(b))
                    begin_form.push_back(expand(car(b)));
                if (b.getType() != D_NIL)
                    throw SchemeException::Expander_Error("不符合cond格式");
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
            if (datum.getType() != D_Pair)
                throw SchemeException::Expander_Error("不符合and格式");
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
            if (datum.getType() != D_Pair)
                throw SchemeException::Expander_Error("不符合or格式");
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
        void expand_pieces(const Datum &model, int k, const std::map<std::string, Datum> &env, std::map<std::string, std::string> &renamed, bool quoted, std::vector<Datum> &pieces)
        {
            std::vector<std::string> Vs;
            sumV_env(model, env, Vs);
            if (Vs.empty())
                throw SchemeException::Expander_Error("省略号前没有模式变量");
            int n = -1;
            for (const auto &v : Vs)
            {
                int len = 0;
                auto c = env.at(v);
                while (c.getType() == D_Pair)
                {
                    len++;
                    c = cdr(c);
                }
                if (c.getType() != D_NIL)
                    throw SchemeException::Expander_Error("省略号匹配的不是列表");
                if (n < 0)
                    n = len;
                else if (n != len)
                    throw SchemeException::Expander_Error("省略号长度不一致");
            }
            for (int i = 0; i < n; i++)
            {
                auto subenv = env;
                for (const auto &v : Vs)
                {
                    auto c = env.at(v);
                    for (int j = 0; j < i; j++)
                        c = cdr(c);
                    subenv.insert_or_assign(v, car(c));
                }
                if (k == 1)
                    pieces.push_back(build(model, subenv, renamed, quoted));
                else
                    expand_pieces(model, k - 1, subenv, renamed, quoted, pieces);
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
                auto head = car(datum);
                if (!quoted && head.getType() == D_Symbol &&
                    static_cast<const SymbolDatum &>(*head.base).value == "quote" &&
                    !env.count("quote"))
                    return Datum(new PairDatum({head, build(cdr(datum), env, renamed, true)}));
                auto rest = cdr(datum);
                int k = 0;
                while (rest.getType() == D_Pair && car(rest).getType() == D_Symbol &&
                       static_cast<const SymbolDatum &>(*car(rest).base).value == "...")
                {
                    k++;
                    rest = cdr(rest);
                }
                if (k > 0)
                {
                    std::vector<Datum> pieces;
                    expand_pieces(car(datum), k, env, renamed, quoted, pieces);
                    auto result = build(rest, env, renamed, quoted);
                    for (int i = static_cast<int>(pieces.size()) - 1; i >= 0; i--)
                        result = Datum(new PairDatum({pieces[i], result}));
                    return result;
                }
                return Datum(new PairDatum({build(car(datum), env, renamed, quoted), build(cdr(datum), env, renamed, quoted)}));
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
                std::map<std::string, int> ell;
                pattern_depths(cdr(r.first), macro, 0, ell);
                if (match(cdr(r.first), cdr(datum), macro, env))
                {
                    check_template(r.second, ell, 0);
                    return expand(build(r.second, env, renamed, false));
                }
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