#include <lo6rs/backends/qt.hpp>
#include <QApplication>
#include <QDialog>
#include <QTimer>
#include <QTreeWidget>
struct CSample : lo6rs::CObject {
    int value = 10;
    LO6RS_DECLARE_CLASS(CSample, lo6rs::CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", lo6rs::integer_type<int>(0, 100));
LO6RS_END_CLASS()
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    CSample s;
    lo6rs::editor::CSession session;
    session.select(s);
    lo6rs::editor::CQtBackend backend;
    bool edited = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        auto* tree = dialog->findChild<QTreeWidget*>("lo6rsProperties");
        if (tree && tree->topLevelItemCount() == 1) {
            tree->topLevelItem(0)->setText(1, "42");
            edited = s.value == 42;
        }
        dialog->accept();
    });
    QTimer::singleShot(2000, &app, &QApplication::closeAllWindows);
    session.present(backend);
    return edited && s.value == 42 ? 0 : 1;
}
