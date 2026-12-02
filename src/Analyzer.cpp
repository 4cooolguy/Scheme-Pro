#include "Analyzer.h"
#include "Exception.h"

#include <utility>

namespace AST {
    ASTNode::ASTNode(ASTNodeBase* value) : root(value) {}
    ASTNode::ASTNode(std::shared_ptr<ASTNodeBase> value) : root(std::move(value)) {}
    ASTNodeBase* ASTNode::operator->() const { return root.get(); }
    ASTNodeBase& ASTNode::operator*() const { return *root; }
    ASTNodeBase* ASTNode::get() const { return root.get(); }
}

namespace Analyzer {
    AST::ASTNode analyze(const Datum_Utility::Datum&, Frame::CompileEnv&)
    {
        // TODO Analyzer: design the AST and analyze the core language.
        throw SchemeException::Analyzer_Error("Analyzer implementation is incomplete");
    }
}
