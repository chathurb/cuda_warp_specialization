#pragma once

#include "clang/Tooling/Tooling.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/Rewrite/Core/Rewriter.h"

#include <string>

using namespace clang;
using namespace clang::tooling;
using namespace clang::ast_matchers;

const std::string isComputeWarpBoolVarName = "__isComputeWarp__";

struct ReadHint {
    std::string base;
    std::string index;
    std::string shm_arr_name;
    std::string cuda_dma_obj_name;
    std::string tmp_name;
};
