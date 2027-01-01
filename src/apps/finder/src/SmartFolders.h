#pragma once

#include "Alert.h"

#include <QDialog>
#include <QFileInfo>
#include <QPointer>
#include <QString>
#include <QTimer>

#include <functional>

class QComboBox;
class QLabel;
class QLineEdit;
class SearchJob;

struct SmartQuery {
    QString name;
    QString root;
    QString text;
    QString kind;
    QString tag;
    int modifiedDays = 0;

    bool isEmpty() const { return text.isEmpty() && kind.isEmpty() && tag.isEmpty() && modifiedDays == 0; }
    QString searchRoot() const;
    bool matches(const QString &path, const QFileInfo &fi) const;
    std::function<bool(const QString &, const QFileInfo &)> matcher() const;

    static QString folder();
    static bool isSmartFolder(const QString &path);
    static SmartQuery load(const QString &path);
    // Saved under this name, with the smart folders' ending; gives its path.
    QString saveAs(const QString &path);
    bool save(const QString &path) const;

    static QList<QPair<QString, QString>> kinds();
};

// Changes what a saved smart folder looks for.
class SmartFolderDialog : public MacDialog {
    Q_OBJECT
public:
    SmartFolderDialog(const QString &file, QWidget *parent);
    ~SmartFolderDialog() override;

signals:
    void saved();

private:
    SmartQuery query() const;
    void recount();
    void save();

    QString m_file;
    QLineEdit *m_name;
    QComboBox *m_where;
    QLineEdit *m_text;
    QComboBox *m_kind;
    QComboBox *m_tag;
    QComboBox *m_modified;
    QLabel *m_count;
    QTimer m_delay;
    QPointer<SearchJob> m_job;
    int m_found = 0;
};
