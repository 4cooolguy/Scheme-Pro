#include "Analyzer.h"
#include "Exception.h"

#include <utility>
using namespace Datum_Utility;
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
        Evaluator::EvalResult eval(Frame::Env&, bool) const override {
            throw std::logic_error("evaluator is not complete.");
        }
    };
    class VariableNode : public AST::ASTNodeBase {
        public:
        int depth, pos;
        explicit VariableNode(int de, int po) : depth(std::move(de)), pos(std::move(po)) {}
        Evaluator::EvalResult eval(Frame::Env&, bool) const override {
            throw std::logic_error("evaluator is not complete.");
        }
    };
}
namespace Analyzer {
    AST::ASTNode analyze(const Datum& datum, Frame::CompileEnv& environment)
    {
        switch (datum.getType()) {
            case Datum_Type::D_Boolean:
            case Datum_Type::D_Character:
            case Datum_Type::D_Integer:
            case Datum_Type::D_Rational:
            case Datum_Type::D_String:
            return AST::ASTNode(new LiteralNode(datum));
            case Datum_Type::D_Symbol:
            
        }
    }
}
