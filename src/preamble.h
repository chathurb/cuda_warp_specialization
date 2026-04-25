#include "defs.h"

class PreambleHandler : public MatchFinder::MatchCallback {
public:
	std::vector<ReadHint> &Hints;
    Rewriter &Rewrite;

    PreambleHandler(Rewriter &R, std::vector<ReadHint> &H) : Rewrite(R), Hints(H) {}

    void run(const MatchFinder::MatchResult &Result) override {
        const CompoundStmt *Body = Result.Nodes.getNodeAs<CompoundStmt>("kernel_body");

        if (!Body) return;

        SourceManager &SM = *Result.SourceManager;
        LangOptions LangOpts = Result.Context->getLangOpts();

        CharSourceRange range = CharSourceRange::getTokenRange(Body->getSourceRange());

        std::string original = Lexer::getSourceText(range, SM, LangOpts).str();
        // Strip leading '{' and trailing '}'
        if (!original.empty()) {
            original = original.substr(1, original.size() - 2);
        }

        std::string newCode = "{\n";

        for (ReadHint r : Hints) {
            newCode += "__shared__ float " + r.shm_arr_name + " [COMPUTE_THREADS_PER_CTA];\n";
        }

        for (ReadHint r : Hints) {
            newCode += "cudaDMASequential<true, 16, DMA_SZ, DMA_THREADS_PER_LD> ";
            newCode += r.cuda_dma_obj_name;
            newCode += "(1, COMPUTE_THREADS_PER_CTA, COMPUTE_THREADS_PER_CTA);\n";
        }

        // newCode += "if (threadIdx.x < COMPUTE_THREADS_PER_CTA) {\n";
        newCode += original;
        // newCode += "}\n";

        // for (ReadHint r : Hints) {
        //     newCode += "if (" + r.cuda_dma_obj_name + ".owns_this_thread()) {\n";
        // }

        newCode += "}";

        Rewrite.ReplaceText(range, newCode);
    }
};

class PreambleConsumer : public ASTConsumer {
public:
    MatchFinder Matcher;
    PreambleHandler Handler;

    PreambleConsumer(Rewriter &R, std::vector<ReadHint> &H) : Handler(R, H) {
        auto kernelMatcher = functionDecl(
                hasAttr(attr::CUDAGlobal),
                hasBody(compoundStmt().bind("kernel_body"))
            );

        Matcher.addMatcher(kernelMatcher, &Handler);
    }

    void HandleTranslationUnit(ASTContext &Context) override {
        Matcher.matchAST(Context);
    }
};

class PreambleAction : public ASTFrontendAction {
public:
    std::string &Output;
	std::vector<ReadHint> &Hints;
    Rewriter Rewrite;

    PreambleAction(std::string &Out, std::vector<ReadHint> &H) : Output(Out), Hints(H) {}

    void EndSourceFileAction() override {
        llvm::raw_string_ostream os(Output);
        Rewrite.getEditBuffer(Rewrite.getSourceMgr().getMainFileID()).write(os);
        os << "\n";
        os.flush();
    }

    std::unique_ptr<ASTConsumer> CreateASTConsumer(CompilerInstance &CI, StringRef file) override {

        Rewrite.setSourceMgr(CI.getSourceManager(), CI.getLangOpts());

        return std::make_unique<PreambleConsumer>(Rewrite, Hints);
    }
};