///
/// @file      UiTranslator.cpp
/// @brief     界面翻译管理器实现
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

#include "UiTranslator.hpp"
#include "AstCore/RunTime.hpp"
#include "AstUiUtil/UiLanguage.hpp"

#include <QCoreApplication>
#include <QDebug>
#include <QStringList>
#include <QTranslator>

#include <algorithm>
#include <cctype>

AST_NAMESPACE_BEGIN

namespace
{


/// @brief 归一化语言码：截断到第一个 '-' 或 '_' 之前，并转小写
std::string normalizeLanguage(const std::string& language)
{
    std::string code = language;
    const size_t pos = code.find_first_of("-_");
    if (pos != std::string::npos)
        code.resize(pos);
    std::transform(code.begin(), code.end(), code.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return code;
}

} // namespace


UiTranslator& UiTranslator::Instance()
{
    static UiTranslator instance;
    return instance;
}


UiTranslator::UiTranslator() = default;


UiTranslator::~UiTranslator()
{
    for (QTranslator* translator : translators_)
    {
        if (QCoreApplication::instance())
            QCoreApplication::removeTranslator(translator);
        delete translator;
    }
    translators_.clear();
}


std::vector<std::string> UiTranslator::supportedLanguages()
{
    return {"zh", "en"};
}


bool UiTranslator::isSupportedLanguage(const std::string& language)
{
    const std::string code = normalizeLanguage(language);
    const std::vector<std::string> languages = supportedLanguages();
    return std::find(languages.begin(), languages.end(), code) != languages.end();
}


std::string UiTranslator::defaultLanguage()
{
    const std::string language = normalizeLanguage(aUiCurrentLanguage());
    if (isSupportedLanguage(language))
        return language;
    // 界面源语言是中文，未知区域时保持原来的中文界面
    return "zh";
}


std::string UiTranslator::currentLanguage() const
{
    return language_;
}


bool UiTranslator::initialize()
{
    if (!language_.empty())
        return true;
    if (setLanguage(defaultLanguage()))
        return true;
    // 默认语言缺少翻译文件时回退到源语言，保证界面始终可用
    return setLanguage("zh");
}


bool UiTranslator::setLanguage(const std::string& language)
{
    const std::string normalized = normalizeLanguage(language);
    if (!isSupportedLanguage(normalized))
    {
        qWarning() << "UiTranslator: unsupported language:" << QString::fromStdString(language);
        return false;
    }

    QCoreApplication* app = QCoreApplication::instance();
    if (!app)
    {
        qWarning() << "UiTranslator: no QCoreApplication instance, cannot install translator";
        return false;
    }

    if (normalized == language_)
        return true;

    // 先加载新翻译文件，全部成功后再替换旧翻译器；加载失败保持当前语言不变
    std::vector<QTranslator*> newTranslators;
    auto loadTranslation = [&newTranslators](const QString& baseName, bool required) -> bool
    {
        QStringList candidates;
        const QString appDir = QCoreApplication::applicationDirPath();
        const QString dataDir = QString::fromStdString(aDataDir());
        candidates << appDir + QLatin1Char('/') + baseName
                   << appDir + QStringLiteral("/translations/") + baseName
                   << dataDir + QLatin1Char('/') + baseName
                   << dataDir + QStringLiteral("/translations/") + baseName;

        for (const QString& path : candidates)
        {
            auto* translator = new QTranslator();
            if (translator->load(path))
            {
                newTranslators.push_back(translator);
                return true;
            }
            delete translator;
        }

        if (required)
        {
            qWarning() << "UiTranslator: failed to load translation" << baseName
                       << "from" << candidates;
        }
        return !required;
    };

    const QString suffix = QString::fromStdString(normalized);
    // 先安装日志域翻译，再安装界面域翻译，让界面域在查找时优先
    loadTranslation(QStringLiteral("Ast_") + suffix + QStringLiteral(".qm"), false);
    if (normalized != "zh")
    {
        // 界面源语言是中文，不需要 AstGUI_zh.qm；其他语言必须有对应的界面翻译
        if (!loadTranslation(QStringLiteral("AstGUI_") + suffix + QStringLiteral(".qm"), true))
        {
            for (QTranslator* translator : newTranslators)
                delete translator;
            return false;
        }
    }

    for (QTranslator* translator : translators_)
    {
        QCoreApplication::removeTranslator(translator);
        delete translator;
    }
    translators_.clear();

    for (QTranslator* translator : newTranslators)
    {
        QCoreApplication::installTranslator(translator);
        translators_.push_back(translator);
    }

    language_ = normalized;
    // 插件元数据等非 Qt 文案共用的语言状态
    aUiSetLanguage(language_);
    emit languageChanged(QString::fromStdString(language_));
    return true;
}

AST_NAMESPACE_END
