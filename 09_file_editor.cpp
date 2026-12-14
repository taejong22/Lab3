#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QSaveFile>
#include <QTextDocument>

class FileEditor : public QMainWindow
{
public:
    FileEditor()
    {
        editor = new QPlainTextEdit(this);
        setCentralWidget(editor);
        resize(700, 460);

        auto *menu = menuBar()->addMenu("파일");
        auto *open_action = menu->addAction("열기");
        auto *save_action = menu->addAction("저장");
        auto *save_as_action = menu->addAction("다른 이름으로 저장");
        open_action->setShortcut(QKeySequence(QKeySequence::Open));
        save_action->setShortcut(QKeySequence(QKeySequence::Save));
        save_as_action->setShortcut(QKeySequence(QKeySequence::SaveAs));

        connect(open_action, &QAction::triggered, this, &FileEditor::openFile);
        connect(save_action, &QAction::triggered, this, [this] { saveFile(false); });
        connect(save_as_action, &QAction::triggered, this, [this] { saveFile(true); });
        connect(editor->document(), &QTextDocument::modificationChanged,
                this, &QWidget::setWindowModified);
        updateTitle();
    }

protected:
    void closeEvent(QCloseEvent *event) override
    {
        if (confirmDiscard())
            event->accept();
        else
            event->ignore();
    }

private:
    QPlainTextEdit *editor;
    QString current_path;

    void updateTitle()
    {
        const QString name = current_path.isEmpty()
            ? QString("제목 없음") : QFileInfo(current_path).fileName();
        setWindowTitle(name + "[*] - 파일 편집기");
    }

    bool confirmDiscard()
    {
        if (!editor->document()->isModified())
            return true;
        const auto choice = QMessageBox::warning(
            this, "파일 편집기", "변경 내용을 저장할까요?",
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
            QMessageBox::Save);
        if (choice == QMessageBox::Save)
            return saveFile(false);
        return choice == QMessageBox::Discard;
    }

    void openFile()
    {
        const QString path = QFileDialog::getOpenFileName(
            this, "텍스트 파일 열기", current_path, "텍스트 파일 (*.txt);;모든 파일 (*)");
        if (path.isEmpty() || !confirmDiscard())
            return;

        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            QMessageBox::warning(this, "열기 실패", file.errorString());
            return;
        }
        const QByteArray contents = file.readAll();
        if (file.error() != QFileDevice::NoError) {
            QMessageBox::warning(this, "읽기 실패", file.errorString());
            return;
        }

        editor->setPlainText(QString::fromUtf8(contents));
        editor->document()->setModified(false);
        current_path = path;
        updateTitle();
    }

    bool saveFile(bool save_as)
    {
        QString path = current_path;
        if (save_as || path.isEmpty())
            path = QFileDialog::getSaveFileName(
                this, "텍스트 파일 저장", path, "텍스트 파일 (*.txt);;모든 파일 (*)");
        if (path.isEmpty())
            return false;

        QSaveFile file(path);
        const QByteArray contents = editor->toPlainText().toUtf8();
        if (!file.open(QIODevice::WriteOnly)
            || file.write(contents) != contents.size()
            || !file.commit()) {
            QMessageBox::warning(this, "저장 실패", file.errorString());
            return false;
        }

        current_path = path;
        editor->document()->setModified(false);
        updateTitle();
        return true;
    }
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    FileEditor editor;
    editor.show();
    return app.exec();
}
