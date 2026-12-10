#pragma once
#define AST_VERSION             "0.6.0-120.g060998a"
#define AST_VERSION_MAJOR       0
#define AST_VERSION_MINOR       6
#define AST_VERSION_ALTER       0
#define AST_VERSION_PRERELEASE  120.g060998a

// ===========================================================================
//  项目编译期配置宏
// ===========================================================================
//
// 用于在编译期启用或关闭项目的特定功能，可按需定义或注释掉。
// 宏只在编译期起作用，改动后需重新编译才能生效；
// 直接修改预编译包里的头文件不会影响已经编译好的库。
//
// 部分宏会改变二进制接口(ABI)，以不同配置编译出的库互不兼容。
// 请确保整个项目（库与调用方）使用同一套配置，
// 不要混用按不同配置编译的库文件和头文件。
// ===========================================================================


#define AST_ENABLE_NAMESPACE 1                   ///< [影响ABI]是否使用命名空间(如果关闭，需要同步更改rules.lua里的qt.moc.flags)


/* #undef AST_ENABLE_OVERRIDE_STDLIB */             ///< 是否允许覆盖标准库的一些函数
/* #undef AST_ENABLE_DATETIME_FORMAT_RFC */         ///< 是否启用RFC系列的其他日期时间格式化，例如RFC 1123、RFC 2822等
/* #undef AST_ENABLE_REDUNDANT */                   ///< 是否启用冗余功能
/* #undef AST_ENABLE_CAPI */                        ///< 是否启用C语言接口
/* #undef AST_ENABLE_DYNAMIX */                     ///< [影响ABI]是否启用对象的 DynaMix 扩展槽，可用于动态扩展和替换对象的多态行为，或作为 userdata 存储额外数据

/* #undef AST_DISABLE_AUTO_DOWNLOAD_DATA */         ///< 是否禁用自动下载数据功能
/* #undef AST_DISABLE_SHARED_LIBRARY_IMPORT */      ///< 是否禁用共享库的导入声明，静态链接本库或把源码并入宿主工程时启用
/* #undef AST_DISABLE_SHARED_LIBRARY_EXPORT */      ///< 是否禁用共享库的导出声明，构建静态库时启用，使编译本库时的 AST_*_API 也为空

/* #undef AST_USE_EIGEN_MATRIX */                   ///< [影响ABI]是否使用 Eigen 库中的矩阵向量定义，否则使用库中内置的类型
/* #undef AST_USE_STD_STRING_VIEW */                ///< [影响ABI]是否使用 std::string_view ，否则使用内置的string_view
/* #undef AST_USE_STD_FILESYSTEM */                 ///< 是否使用 std::filesystem，如果存在的话，否则使用内置的filesystem
/* #undef AST_USE_STD_FILESYSTEM_EXPERIMENTAL */    ///< 是否选择使用 std::experimental::filesystem 的c++实验特性，如果可用的话
/* #undef AST_USE_QUATERNION_ROTATION */            ///< [影响ABI] Rotation 是否以四元数为内部实现，否则使用旋转矩阵作为内部实现
/* #undef AST_USE_VECTORIZE */                      ///< 是否启用向量化指令，例如 SSE2、AVX、AVX2 等（需同时用 /arch:AVX2 或 -mavx2 -mfma 编译），否则用标量实现

/* #undef AST_USE_CRT_SAFE */                       ///< [已废弃]是否使用CRT安全函数，例如_wfopen_s、_wfreopen_s等（已废弃，这些函数无法共享文件，即同时打开相同文件，在一些情况下有问题）
