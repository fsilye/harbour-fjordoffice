// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "CompoundFile.h"

#include <QByteArray>
#include <QIODevice>
#include <QVector>
#include <QtEndian>

namespace
{
    const int HeaderSize = 512;
    const int DirectoryEntrySize = 128;
    const int TableStartsInHeader = 109;
    const quint32 EndOfChain = 0xFFFFFFFE;
    const quint32 LastSector = 0xFFFFFFFA; // the numbers above it have other meanings

    quint32 number(const QByteArray &data, int offset)
    {
        return qFromLittleEndian<quint32>(reinterpret_cast<const uchar *>(data.constData()) + offset);
    }

    quint16 shortNumber(const QByteArray &data, int offset)
    {
        return qFromLittleEndian<quint16>(reinterpret_cast<const uchar *>(data.constData()) + offset);
    }

    class Container
    {
    public:
        Container(QIODevice &file, const QByteArray &header)
            : m_file(file)
            , m_header(header)
        {
        }

        bool check()
        {
            const int shift = shortNumber(m_header, 30);
            const int smallShift = shortNumber(m_header, 32);
            if ((shift != 9 && shift != 12) || smallShift != 6)
                return false;
            m_sectorSize = 1 << shift;
            // The last sector may be shorter. The header takes a whole one.
            m_sectors = (m_file.size() + m_sectorSize - 1) / m_sectorSize - 1;
            if (m_sectors <= 0 || !readTable())
                return false;
            QVector<quint32> directory, smallTable;
            if (!follow(m_table, number(m_header, 48), &directory) || directory.isEmpty()
                    || (number(m_header, 64) > 0 && !follow(m_table, number(m_header, 60), &smallTable)))
                return false;
            return checkEntries(directory, readNumbers(smallTable));
        }

    private:
        QByteArray sector(quint32 index)
        {
            m_file.seek(qint64(index + qint64(1)) * m_sectorSize);
            QByteArray data = m_file.read(m_sectorSize);
            if (data.size() < m_sectorSize)
                data.append(QByteArray(m_sectorSize - data.size(), '\0'));
            return data;
        }

        QVector<quint32> readNumbers(const QVector<quint32> &sectors)
        {
            QVector<quint32> numbers;
            for (quint32 index : sectors) {
                const QByteArray data = sector(index);
                for (int i = 0; i < m_sectorSize; i += 4)
                    numbers.append(number(data, i));
            }
            return numbers;
        }

        // The table that says which sector comes after each one
        bool readTable()
        {
            const quint32 count = number(m_header, 44);
            if (count == 0 || count > m_sectors)
                return false;
            QVector<quint32> places;
            for (int i = 0; i < TableStartsInHeader; ++i)
                places.append(number(m_header, 76 + 4 * i));
            quint32 next = number(m_header, 68);
            for (qint64 steps = 0; quint32(places.size()) < count; ++steps) {
                if (next >= m_sectors || steps > m_sectors)
                    return false;
                const QByteArray more = sector(next);
                for (int i = 0; i < m_sectorSize - 4; i += 4)
                    places.append(number(more, i));
                next = number(more, m_sectorSize - 4);
            }
            places.resize(int(count));
            for (quint32 place : places)
                if (place >= m_sectors)
                    return false;
            m_table = readNumbers(places);
            return true;
        }

        // Returns false if the chain leaves the table or the file, or never ends
        bool follow(const QVector<quint32> &table, quint32 start, QVector<quint32> *chain)
        {
            const bool large = &table == &m_table;
            for (quint32 index = start; index != EndOfChain; index = table.at(int(index))) {
                if (index >= LastSector || index >= quint32(table.size()) || (large && index >= m_sectors)
                        || chain->size() >= table.size())
                    return false;
                chain->append(index);
            }
            return true;
        }

        bool checkEntries(const QVector<quint32> &directory, const QVector<quint32> &smallTable)
        {
            const quint32 smallLimit = number(m_header, 56);
            const quint32 entries = quint32(directory.size() * (m_sectorSize / DirectoryEntrySize));
            for (quint32 index : directory) {
                const QByteArray data = sector(index);
                for (int at = 0; at < m_sectorSize; at += DirectoryEntrySize) {
                    const int type = data.at(at + 66);
                    if (type == 0)
                        continue;
                    if (shortNumber(data, at + 64) > 64)
                        return false;
                    for (int link : {68, 72, 76}) {
                        const quint32 other = number(data, at + link);
                        if (other != 0xFFFFFFFF && other >= entries)
                            return false;
                    }
                    const quint32 size = number(data, at + 120);
                    const bool root = type == 5;
                    if ((type != 2 && !root) || size == 0)
                        continue;
                    const bool small = !root && size < smallLimit;
                    const qint64 unit = small ? 64 : m_sectorSize;
                    QVector<quint32> chain;
                    if (!follow(small ? smallTable : m_table, number(data, at + 116), &chain)
                            || chain.size() * unit < qint64(size))
                        return false;
                }
            }
            return true;
        }

        QIODevice &m_file;
        const QByteArray m_header;
        int m_sectorSize = 0;
        qint64 m_sectors = 0;
        QVector<quint32> m_table;
    };
}

bool CompoundFile::isIntact(QIODevice &file)
{
    file.seek(0);
    const QByteArray header = file.read(HeaderSize);
    if (!header.startsWith("\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1"))
        return true;
    return header.size() == HeaderSize && Container(file, header).check();
}
