#include <lo6rs/backends/qt.hpp>
#include <QApplication>
#include <QDialog>
#include <QTimer>
#include <QTreeWidget>
#include "editor_backend_fixture.hpp"

int main(int argc, char** argv_ptr) {
    QApplication app(argc, argv_ptr);
    CSample s;
    lo6rs::editor::CSession session;
    session.select(s);
    lo6rs::editor::CQtBackend backend;
    bool edited_bool = false;
    QTimer::singleShot(0, [&] {
        auto* dialog_ptr = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog_ptr)
            return;
        auto* tree_ptr = dialog_ptr->findChild<QTreeWidget*>("lo6rsProperties");
        if (tree_ptr && tree_ptr->topLevelItemCount() == 1) {
            tree_ptr->topLevelItem(0)->setText(1, "42");
            edited_bool = s.m_value == 42;
        }
        dialog_ptr->accept();
    });
    QTimer::singleShot(2000, &app, &QApplication::closeAllWindows);
    session.present(backend);
    return edited_bool && s.m_value == 42 ? 0 : 1;
}
