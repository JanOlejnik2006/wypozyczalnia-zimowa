#include "dokumenty/pdf.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QPageSize>
#include <QPdfWriter>
#include <QTextDocument>
#include <QUrl>

bool zapiszHtmlJakoPdf(const QString& html, const QString& tytul, const QString& plik, QString* blad)
{
    QTextDocument dokument;
    dokument.setHtml(html);
    QPdfWriter pdf(plik);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0));   // 2 cm marginesu dodaje sam QTextDocument::print
    pdf.setTitle(tytul);
    dokument.print(&pdf);
    if (QFileInfo(plik).size() > 0) {
        return true;
    }
    if (blad) *blad = "nie można zapisać pliku " + QDir::toNativeSeparators(plik);
    return false;
}

bool otworzPdf(const QString& plik, QString* blad)
{
    if (QDesktopServices::openUrl(QUrl::fromLocalFile(plik))) {
        return true;
    }
    if (blad) *blad = "nie ma programu do otwierania PDF; plik: " + QDir::toNativeSeparators(plik);
    return false;
}
