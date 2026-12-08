#include "LineBuffer.h"

LineBuffer::LineBuffer(int maxLineSize)
    : m_maxLineSize(maxLineSize)
{
}

void LineBuffer::append(const QByteArray &data)
{
    if (!m_overflow)
        m_buffer.append(data);
}

QList<QByteArray> LineBuffer::takeLines()
{
    QList<QByteArray> lines;
    if (m_overflow)
        return lines;

    qsizetype start = 0;
    qsizetype end = m_buffer.indexOf('\n', start);
    while (end >= 0) {
        QByteArray line = m_buffer.mid(start, end - start);
        start = end + 1;

        // Tolère les fins de ligne Windows (\r\n), par exemple depuis telnet.
        if (line.endsWith('\r'))
            line.chop(1);

        if (line.size() > m_maxLineSize) {
            m_overflow = true;
            m_buffer.clear();
            return lines; // les lignes valides qui précèdent sont tout de même rendues
        }
        if (!line.isEmpty())
            lines.append(line);

        end = m_buffer.indexOf('\n', start);
    }
    m_buffer.remove(0, start);

    // Ligne inachevée déjà trop longue : elle ne pourra jamais devenir valide.
    // On coupe tout de suite plutôt que de laisser un client remplir la mémoire.
    if (m_buffer.size() > m_maxLineSize) {
        m_overflow = true;
        m_buffer.clear();
    }
    return lines;
}

bool LineBuffer::hasOverflow() const
{
    return m_overflow;
}

void LineBuffer::clear()
{
    m_buffer.clear();
    m_overflow = false;
}
