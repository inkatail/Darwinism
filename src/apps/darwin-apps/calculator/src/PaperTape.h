#pragma once

#include "TapeText.h"

#include "AquaWindow.h"

#include <memory>

class QPrinter;
class QTextEdit;

// Window with the calculations made so far
// (docs/re/RE_SPEC_Calculator.md, "Paper tape, speech, large type").
class PaperTape : public Aqua::Window {
    Q_OBJECT
public:
    explicit PaperTape(TapeText &tape);
    ~PaperTape() override;

    // Whether there is something to save or print.
    bool isUsable() const;

    void saveAs();
    void pageSetup(QWidget *parent);
    void print();

signals:
    void closedByUser();
    void usableChanged();

protected:
    void closeEvent(QCloseEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    QPrinter *printer();

    TapeText &m_tape;
    QTextEdit *m_text;
    std::unique_ptr<QPrinter> m_printer;
};
