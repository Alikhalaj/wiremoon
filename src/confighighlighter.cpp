#include "confighighlighter.h"

void ConfigHighlighter::setColors(const QColor &section, const QColor &key, const QColor &comment) {
    m_section = section;
    m_key = key;
    m_comment = comment;
    rehighlight();
}

void ConfigHighlighter::highlightBlock(const QString &text) {
    const int comment = text.indexOf('#');
    const int end = comment < 0 ? int(text.size()) : comment;
    if (text.trimmed().startsWith('[')) {
        QTextCharFormat format;
        format.setForeground(m_section);
        format.setFontWeight(QFont::Bold);
        setFormat(0, end, format);
    } else if (const int equals = text.indexOf('='); equals > 0 && equals < end) {
        setFormat(0, equals + 1, m_key);
    }
    if (comment >= 0)
        setFormat(comment, int(text.size()) - comment, m_comment);
}
