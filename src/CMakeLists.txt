find_package(LLVM REQUIRED CONFIG)
find_package(Clang REQUIRED CONFIG)

add_executable(cuda_transform tool.cpp)

target_include_directories(cuda_transform PRIVATE
  ${LLVM_INCLUDE_DIRS}
  ${CLANG_INCLUDE_DIRS}
)

target_link_libraries(cuda_transform
	clang-cpp
	LLVM
)
