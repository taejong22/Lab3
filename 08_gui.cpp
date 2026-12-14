#include <QApplication>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QWidget window;
    window.setWindowTitle("GUI 실습");
    window.resize(380, 140);

    auto *layout = new QVBoxLayout(&window);
    auto *input = new QLineEdit(&window);
    auto *button = new QPushButton("출력", &window);
    auto *result = new QLabel("입력한 내용이 여기에 표시됩니다.", &window);
    input->setPlaceholderText("문자열 입력");
    result->setTextFormat(Qt::PlainText);
    layout->addWidget(input);
    layout->addWidget(button);
    layout->addWidget(result);

    QObject::connect(button, &QPushButton::clicked, &window, [input, result] {
        result->setText(input->text());
    });

    window.show();
    return app.exec();
}
