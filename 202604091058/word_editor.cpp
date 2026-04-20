#include "word_editor.h"
#include <QAxObject>
#include <QDebug>
#include <QFileInfo>

WordEditor::WordEditor(QObject *parent) : QObject(parent)
{
    m_document = nullptr;
    m_documentOpen = false;
    m_currentDocPath = QString();
    initializeCom();
}

bool WordEditor::initializeCom()
{
    // 初始化COM库
    // 在Qt中，QAxObject会自动处理COM初始化
    return true;
}

void WordEditor::cleanupCom()
{
    // 清理COM库
    // 在Qt中，QAxObject会自动处理COM清理
}

bool WordEditor::openDocument(const QString &docPath)
{
    if (!QFileInfo(docPath).exists()) {
        qWarning() << "Document not found:" << docPath;
        return false;
    }
    
    try {
        QAxObject *word = new QAxObject("Word.Application", this);
        word->setProperty("Visible", false);
        
        QAxObject *documents = word->querySubObject("Documents");
        QAxObject *document = documents->querySubObject("Open(const QString&)", docPath);
        
        if (!document) {
            qWarning() << "Failed to open document";
            word->dynamicCall("Quit()");
            delete word;
            return false;
        }
        
        m_document = document;
        m_documentOpen = true;
        m_currentDocPath = docPath;
        
        return true;
    } catch (const std::exception &e) {
        qWarning() << "Error opening document:" << e.what();
        return false;
    }
}

bool WordEditor::saveDocument(const QString &docPath)
{
    if (!m_documentOpen || !m_document) {
        qWarning() << "No document open";
        return false;
    }
    
    try {
        QAxObject *document = static_cast<QAxObject*>(m_document);
        if (!docPath.isEmpty()) {
            document->dynamicCall("SaveAs(const QString&)", docPath);
            m_currentDocPath = docPath;
        } else {
            document->dynamicCall("Save()");
        }
        return true;
    } catch (const std::exception &e) {
        qWarning() << "Error saving document:" << e.what();
        return false;
    }
}

void WordEditor::closeDocument()
{
    if (m_documentOpen && m_document) {
        try {
            QAxObject *document = static_cast<QAxObject*>(m_document);
            document->dynamicCall("Close(bool)", false); // false = don't save changes
            delete document;
            m_document = nullptr;
            m_documentOpen = false;
            m_currentDocPath = QString();
        } catch (const std::exception &e) {
            qWarning() << "Error closing document:" << e.what();
        }
    }
}

bool WordEditor::deleteText(int start, int end)
{
    if (!m_documentOpen || !m_document) {
        qWarning() << "No document open";
        return false;
    }
    
    try {
        QAxObject *document = static_cast<QAxObject*>(m_document);
        QAxObject *selection = document->querySubObject("Selection");
        selection->dynamicCall("SetRange(int, int)", start, end);
        selection->dynamicCall("Delete()");
        delete selection;
        return true;
    } catch (const std::exception &e) {
        qWarning() << "Error deleting text:" << e.what();
        return false;
    }
}

bool WordEditor::insertText(int position, const QString &text)
{
    if (!m_documentOpen || !m_document) {
        qWarning() << "No document open";
        return false;
    }
    
    try {
        QAxObject *document = static_cast<QAxObject*>(m_document);
        QAxObject *selection = document->querySubObject("Selection");
        selection->dynamicCall("SetRange(int, int)", position, position);
        selection->setProperty("Text", text);
        delete selection;
        return true;
    } catch (const std::exception &e) {
        qWarning() << "Error inserting text:" << e.what();
        return false;
    }
}

bool WordEditor::replaceText(int start, int end, const QString &text)
{
    if (!m_documentOpen || !m_document) {
        qWarning() << "No document open";
        return false;
    }
    
    try {
        QAxObject *document = static_cast<QAxObject*>(m_document);
        QAxObject *selection = document->querySubObject("Selection");
        selection->dynamicCall("SetRange(int, int)", start, end);
        selection->setProperty("Text", text);
        delete selection;
        return true;
    } catch (const std::exception &e) {
        qWarning() << "Error replacing text:" << e.what();
        return false;
    }
}

bool WordEditor::setBold(int start, int end, bool bold)
{
    if (!m_documentOpen || !m_document) {
        qWarning() << "No document open";
        return false;
    }
    
    try {
        QAxObject *document = static_cast<QAxObject*>(m_document);
        QAxObject *selection = document->querySubObject("Selection");
        selection->dynamicCall("SetRange(int, int)", start, end);
        QAxObject *font = selection->querySubObject("Font");
        font->setProperty("Bold", bold);
        delete font;
        delete selection;
        return true;
    } catch (const std::exception &e) {
        qWarning() << "Error setting bold:" << e.what();
        return false;
    }
}

bool WordEditor::setItalic(int start, int end, bool italic)
{
    if (!m_documentOpen || !m_document) {
        qWarning() << "No document open";
        return false;
    }
    
    try {
        QAxObject *document = static_cast<QAxObject*>(m_document);
        QAxObject *selection = document->querySubObject("Selection");
        selection->dynamicCall("SetRange(int, int)", start, end);
        QAxObject *font = selection->querySubObject("Font");
        font->setProperty("Italic", italic);
        delete font;
        delete selection;
        return true;
    } catch (const std::exception &e) {
        qWarning() << "Error setting italic:" << e.what();
        return false;
    }
}

bool WordEditor::setFontColor(int start, int end, const QString &color)
{
    if (!m_documentOpen || !m_document) {
        qWarning() << "No document open";
        return false;
    }
    
    try {
        QAxObject *document = static_cast<QAxObject*>(m_document);
        QAxObject *selection = document->querySubObject("Selection");
        selection->dynamicCall("SetRange(int, int)", start, end);
        QAxObject *font = selection->querySubObject("Font");
        font->setProperty("Color", color);
        delete font;
        delete selection;
        return true;
    } catch (const std::exception &e) {
        qWarning() << "Error setting font color:" << e.what();
        return false;
    }
}

bool WordEditor::setAlignment(int start, int end, const QString &alignment)
{
    if (!m_documentOpen || !m_document) {
        qWarning() << "No document open";
        return false;
    }
    
    try {
        QAxObject *document = static_cast<QAxObject*>(m_document);
        QAxObject *selection = document->querySubObject("Selection");
        selection->dynamicCall("SetRange(int, int)", start, end);
        
        int alignValue = 0;
        if (alignment == "left") alignValue = 0;
        else if (alignment == "center") alignValue = 1;
        else if (alignment == "right") alignValue = 2;
        else if (alignment == "justify") alignValue = 3;
        
        selection->setProperty("ParagraphFormat.Alignment", alignValue);
        delete selection;
        return true;
    } catch (const std::exception &e) {
        qWarning() << "Error setting alignment:" << e.what();
        return false;
    }
}

bool WordEditor::addHeading(int position, const QString &text, int level)
{
    if (!m_documentOpen || !m_document) {
        qWarning() << "No document open";
        return false;
    }
    
    try {
        QAxObject *document = static_cast<QAxObject*>(m_document);
        QAxObject *selection = document->querySubObject("Selection");
        selection->dynamicCall("SetRange(int, int)", position, position);
        selection->setProperty("Text", text);
        
        QAxObject *paragraphFormat = selection->querySubObject("ParagraphFormat");
        paragraphFormat->setProperty("Style", QString("Heading %1").arg(level));
        
        delete paragraphFormat;
        delete selection;
        return true;
    } catch (const std::exception &e) {
        qWarning() << "Error adding heading:" << e.what();
        return false;
    }
}

bool WordEditor::createList(int start, int end, bool ordered)
{
    if (!m_documentOpen || !m_document) {
        qWarning() << "No document open";
        return false;
    }
    
    try {
        QAxObject *document = static_cast<QAxObject*>(m_document);
        QAxObject *selection = document->querySubObject("Selection");
        selection->dynamicCall("SetRange(int, int)", start, end);
        
        if (ordered) {
            selection->dynamicCall("Range.ListFormat.ApplyNumberDefault()");
        } else {
            selection->dynamicCall("Range.ListFormat.ApplyBulletDefault()");
        }
        
        delete selection;
        return true;
    } catch (const std::exception &e) {
        qWarning() << "Error creating list:" << e.what();
        return false;
    }
}

bool WordEditor::insertTable(int position, int rows, int columns)
{
    if (!m_documentOpen || !m_document) {
        qWarning() << "No document open";
        return false;
    }
    
    try {
        QAxObject *document = static_cast<QAxObject*>(m_document);
        QAxObject *selection = document->querySubObject("Selection");
        selection->dynamicCall("SetRange(int, int)", position, position);
        
        QAxObject *tables = document->querySubObject("Tables");
        tables->dynamicCall("Add(QVariant, int, int)", selection->asVariant(), rows, columns);
        
        delete tables;
        delete selection;
        return true;
    } catch (const std::exception &e) {
        qWarning() << "Error inserting table:" << e.what();
        return false;
    }
}

bool WordEditor::insertPageBreak(int position)
{
    if (!m_documentOpen || !m_document) {
        qWarning() << "No document open";
        return false;
    }
    
    try {
        QAxObject *document = static_cast<QAxObject*>(m_document);
        QAxObject *selection = document->querySubObject("Selection");
        selection->dynamicCall("SetRange(int, int)", position, position);
        selection->dynamicCall("InsertBreak(int)", 7); // 7 = wdPageBreak
        
        delete selection;
        return true;
    } catch (const std::exception &e) {
        qWarning() << "Error inserting page break:" << e.what();
        return false;
    }
}

bool WordEditor::exportToPdf(const QString &pdfPath)
{
    if (!m_documentOpen || !m_document) {
        qWarning() << "No document open";
        return false;
    }
    
    try {
        QAxObject *document = static_cast<QAxObject*>(m_document);
        document->dynamicCall("ExportAsFixedFormat(int, const QString&)", 17, pdfPath); // 17 = wdExportFormatPDF
        return true;
    } catch (const std::exception &e) {
        qWarning() << "Error exporting to PDF:" << e.what();
        return false;
    }
}

bool WordEditor::isDocumentOpen() const
{
    return m_documentOpen;
}

QString WordEditor::getDocumentContent()
{
    if (!m_documentOpen || !m_document) {
        qWarning() << "No document open";
        return QString();
    }
    
    try {
        QAxObject *document = static_cast<QAxObject*>(m_document);
        QAxObject *content = document->querySubObject("Content");
        QString text = content->property("Text").toString();
        delete content;
        return text;
    } catch (const std::exception &e) {
        qWarning() << "Error getting document content:" << e.what();
        return QString();
    }
}
