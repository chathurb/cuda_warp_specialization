#include <clang/AST/Expr.h>
#include <clang/AST/Stmt.h>
#include <llvm/Support/raw_ostream.h>
#include <memory>
#include <fstream>
#include <sstream>
#include <vector>

#include "defs.h"
#include "preamble.h"
#include "replace.h"

static llvm::cl::OptionCategory ToolCategory("cuda-transform");

int main(int argc, const char **argv) {
    std::vector<std::string> args = {
        "-x", "cuda",
        argv[2],
    };

    std::ifstream file(argv[1]);
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string code = buffer.str();

    std::vector<ReadHint> hints = {
        ReadHint{"x", "idx", "sdata_0", "dma_ld_0", "tmp_0"},
        ReadHint{"y", "idx", "sdata_1", "dma_ld_1", "tmp_1"},
    };

    std::string output;

    bool ok = runToolOnCodeWithArgs(std::make_unique<PreambleAction>(output, hints), code, args);

    if (!ok) return -1;

    // llvm::outs() << output;

    code = output;
    output.clear();

    ok = runToolOnCodeWithArgs(std::make_unique<MyFrontendAction>(output, hints), code, args);

    llvm::outs() << output;
}
