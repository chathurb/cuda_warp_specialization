#include "defs.h"
#include <vector>

const std::string accessComputeTag = "access_compute";
const std::string accessDMATag = "access_dma";

class ReplaceHandler : public MatchFinder::MatchCallback {
public:
    Rewriter &Rewrite;
    ReadHint &Hint;

    ReplaceHandler(Rewriter &R, ReadHint &H) : Rewrite(R), Hint(H) {}

    void run(const MatchFinder::MatchResult &Result) override {
        const auto *ASE = Result.Nodes.getNodeAs<ArraySubscriptExpr>(accessComputeTag);
        if (ASE) {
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
                Rewrite.ReplaceText(range, Hint.tmp_name);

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

                std::string code = "";
                code += Hint.cuda_dma_obj_name + ".wait_for_dma_finish();\n";
                code += "float " + Hint.tmp_name + " = " + Hint.shm_arr_name + "[threadIdx.x];\n";
                code += Hint.cuda_dma_obj_name + ".start_async_dma();\n";

                Rewrite.InsertText(insertLoc, code, true, true);
            }
        }

        ASE = Result.Nodes.getNodeAs<ArraySubscriptExpr>(accessDMATag);
        if (ASE) {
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

                SourceManager &SM = *Result.SourceManager;
                LangOptions LangOpts = Result.Context->getLangOpts();

                CharSourceRange range = CharSourceRange::getTokenRange(targetStmt->getSourceRange());

                SourceLocation insertLoc = targetStmt->getBeginLoc();

                std::string code = "";
                code += Hint.cuda_dma_obj_name + ".execute_dma(&"; 
                code += Hint.base + "[" + Hint.index + "]" ;
                code += ", " + Hint.shm_arr_name + ")";

                Rewrite.ReplaceText(range, code);
            }
        }
    }
};

class ReadConsumer : public ASTConsumer {
public:
    MatchFinder Matcher;
    std::vector<ReadHint> &Hints;

    ReadConsumer(Rewriter &R, std::vector<ReadHint> &H) : Hints(H) {
        for (ReadHint &h : Hints) {
            auto accessMatcher =  arraySubscriptExpr(
                    hasBase(ignoringParenImpCasts(
                        declRefExpr(to(varDecl(hasName(h.base))))
                    )),
                    hasIndex(ignoringParenImpCasts(
                        declRefExpr(to(varDecl(hasName(h.index))))
                    )),
                    hasAncestor(
                        ifStmt(
                            hasCondition(
                                ignoringParenImpCasts(
                                    declRefExpr(
                                        to(varDecl(hasName(isComputeWarpBoolVarName)))
                                    )
                                )
                            )
                        )
                    )
                ).bind(accessComputeTag);

            Matcher.addMatcher(accessMatcher, new ReplaceHandler(R, h));

            auto dmaMatcher =  arraySubscriptExpr(
                    hasBase(ignoringParenImpCasts(
                        declRefExpr(to(varDecl(hasName(h.base))))
                    )),
                    hasIndex(ignoringParenImpCasts(
                        declRefExpr(to(varDecl(hasName(h.index))))
                    )),
                    hasAncestor(
                        ifStmt(
                            hasCondition(
                                ignoringParenImpCasts(
                                    cxxMemberCallExpr(
                                        callee(
                                            cxxMethodDecl(hasName("owns_this_thread"))
                                        ),
                                        on(
                                            declRefExpr(
                                                to(varDecl(hasName(h.cuda_dma_obj_name)))
                                            )
                                        )
                                    )
                                )
                            )
                        )
                    )
                ).bind(accessDMATag);

            Matcher.addMatcher(dmaMatcher, new ReplaceHandler(R, h));
        }
    }

    void HandleTranslationUnit(ASTContext &Context) override {
        Matcher.matchAST(Context);
    }
};

class MyFrontendAction : public ASTFrontendAction {
public:
    std::string &Output;
    Rewriter Rewrite;
    std::vector<ReadHint> &Hints;

    MyFrontendAction(std::string &Out, std::vector<ReadHint> &H) : Output(Out), Hints(H) {}

    void EndSourceFileAction() override {
        llvm::raw_string_ostream os(Output);
        Rewrite.getEditBuffer(Rewrite.getSourceMgr().getMainFileID()).write(os);
        os << "\n";
        os.flush();
    }

    std::unique_ptr<ASTConsumer> CreateASTConsumer(CompilerInstance &CI, StringRef file) override {

        Rewrite.setSourceMgr(CI.getSourceManager(), CI.getLangOpts());

        return std::make_unique<ReadConsumer>(Rewrite, Hints);
    }
};