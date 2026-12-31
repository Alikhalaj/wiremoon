#pragma once

#include <QColor>
#include <QSyntaxHighlighter>

// Colors a WireGuard configuration: sections, keys, and comments.
class ConfigHighlighter : public QSyntaxHighlighter {
    Q_OBJECT

public:
    using QSyntaxHighlighter::QSyntaxHighlighter;
    void setColors(const QColor &section, const QColor &key, const QColor &comment);

protected:
    void highlightBlock(const QString &text) override;

private:
    QColor m_section;
    QColor m_key;
    QColor m_comment;
};
