///
/// @file      UiTranslator.hpp
/// @brief     界面翻译管理器
/// @details   负责加载、安装、切换 Qt 翻译文件，并同步插件元数据的界面语言
/// @author    axel
/// @date      2026-12-20
/// @copyright 版权所有 (C) 2026-present, SpaceAST项目.
///
/// SpaceAST项目（https://github.com/space-ast/ast）
/// 本软件基于 Apache 2.0 开源许可证分发。
/// 您可在遵守许可证条款的前提下使用、修改和分发本软件。
/// 许可证全文请见：
///
///    http://www.apache.org/licenses/LICENSE-2.0
///
/// 重要须知：
/// 软件按"现有状态"提供，无任何明示或暗示的担保条件。
/// 除非法律要求或书面同意，作者与贡献者不承担任何责任。
/// 使用本软件所产生的风险，需由您自行承担。

#pragma once

#include "AstGlobal.h"
#include <QObject>
#include <QString>
#include <string>
#include <vector>

class QTranslator;

AST_NAMESPACE_BEGIN

/*!
    @addtogroup
    @{
*/

/// @brief 界面翻译管理器（进程级单例）
/// @details`。
/// - Qt 在安装/移除翻译器时会向所有顶层窗口发送 QEvent::LanguageChange
/// - 窗口应在 changeEvent() 中重新设置需要随语言变化的文案
/// - 只能在主线程使用
class AST_UIUTIL_API UiTranslator : public QObject
{
    Q_OBJECT

public:
    /// @brief 进程级单例
    static UiTranslator& Instance();

    /// @brief 支持的界面语言主语言码（如 "zh"、"en"）
    static std::vector<std::string> supportedLanguages();

    /// @brief 判断语言是否受支持，带区域的语言码会先归一化
    static bool isSupportedLanguage(const std::string& language);

    /// @brief 默认界面语言：显式设置 → AST_UI_LANG → 系统区域，均不受支持时回退到 "zh"
    static std::string defaultLanguage();

    /// @brief 当前界面语言主语言码，尚未初始化时为空串
    std::string currentLanguage() const;

    /// @brief 按 defaultLanguage() 初始化，只能在没有指定语言时使用
    /// @return 成功返回 true
    bool initialize();

    /// @brief 切换界面语言
    /// @param language 主语言码或带区域的语言码，如 "en"、"en-US"、"zh-CN"
    /// @return 成功返回 true；语言不受支持、缺少翻译文件或没有 QCoreApplication 实例时
    ///         返回 false，并保持当前语言不变
    bool setLanguage(const std::string& language);

signals:
    /// @brief 语言切换成功后发出
    void languageChanged(const QString& language);

private:
    UiTranslator();
    ~UiTranslator() override;

    std::vector<QTranslator*> translators_{};
    std::string language_{};
};

/*! @} */

AST_NAMESPACE_END
