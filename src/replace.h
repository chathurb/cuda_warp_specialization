#include "defs.h"

class ReplaceHandler : public MatchFinder::MatchCallback {
public:
    Rewriter &Rewrite;

    ReplaceHandler(Rewriter &R) : Rewrite(R) {}

    void run(const MatchFinder::MatchResult &Result) override {
        const auto *ASE = Result.Nodes.getNodeAs<ArraySubscriptExpr>("access");
        if (!ASE) return;

        // ASE->dump();

        auto parents = Result.Context->getParents(*ASE);

        bool isWrite = false;

        const BinaryOperator *BO;
        for (const auto &p : parents) {
            BO = p.get<BinaryOperator>();
            if (BO && BO->isAssignmentOp() && BO->getLHS() == ASE) {
                isWrite = true;
                break;
            }
        }

        if (!isWrite) {
            SourceRange range = ASE->getSourceRange();
            Rewrite.ReplaceText(range, "tmp_x");

            const Stmt *current = ASE;
            const Stmt *targetStmt = nullptr;

            while (true) {
                auto parents = Result.Context->getParents(*current);
                if (parents.empty()) break;
        
                if (const Stmt *parentStmt = parents[0].get<Stmt>()) {
                
                    if (isa<CompoundStmt>(parentStmt)) {
                        targetStmt = current;
                        break;
                    }
                
                    current = parentStmt;
                } else {
                    break;
                }
            }

            if (!targetStmt) return;

            SourceLocation insertLoc = targetStmt->getBeginLoc();

            std::string code =
                "dma_ld_x_0.wait_for_dma_finish();\n"
                "float tmp_x = sdata_x0[threadIdx.x];\n"
                "dma_ld_x_0.start_async_dma();\n";

            Rewrite.InsertText(insertLoc, code, true, true);
        }
    }
};

class ReadConsumer : public ASTConsumer {
public:
    MatchFinder Matcher;
    ReplaceHandler Handler;

    ReadConsumer(Rewriter &R) : Handler(R) {
        auto accessMatcher = arraySubscriptExpr(
                hasBase(ignoringParenImpCasts(
                    declRefExpr(to(varDecl(hasName("x"))))
                )),
                hasIndex(ignoringParenImpCasts(
                    declRefExpr(to(varDecl(hasName("idx"))))
                ))
            ).bind("access");

        Matcher.addMatcher(accessMatcher, &Handler);
    }

    void HandleTranslationUnit(ASTContext &Context) override {
        Matcher.matchAST(Context);
    }
};

class MyFrontendAction : public ASTFrontendAction {
public:
    std::string &Output;
    Rewriter Rewrite;

    MyFrontendAction(std::string &Out) : Output(Out) {}

    void EndSourceFileAction() override {
        llvm::raw_string_ostream os(Output);
        Rewrite.getEditBuffer(Rewrite.getSourceMgr().getMainFileID()).write(os);
        os << "\n";
        os.flush();
    }

    std::unique_ptr<ASTConsumer> CreateASTConsumer(CompilerInstance &CI, StringRef file) override {

        Rewrite.setSourceMgr(CI.getSourceManager(), CI.getLangOpts());

        return std::make_unique<ReadConsumer>(Rewrite);
    }
};