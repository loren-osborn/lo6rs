#include <lo6rs/backends/qt.hpp>
#include <QApplication>
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QInputDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QVBoxLayout>
namespace lo6rs::editor {
namespace {
QString qtext(std::string_view s) {
    return QString::fromUtf8(s.data(), static_cast<int>(s.size()));
}
} // namespace
std::optional<std::string> CQtBackend::prompt(const CProperty& property, std::string_view current) {
    return promptText(property.name().m_human, current);
}
std::optional<std::string> CQtBackend::promptInferred(const CReflectedPropertyView& property,
                                                      std::string_view current) {
    return promptText(property.name().m_human, current);
}
std::optional<std::string> CQtBackend::promptText(std::string_view label,
                                                  std::string_view current) {
    bool ok_bool = false;
    auto result = QInputDialog::getText(QApplication::activeModalWidget(), qtext(label),
                                        qtext(label), QLineEdit::Normal, qtext(current), &ok_bool);
    if (!ok_bool)
        return std::nullopt;
    return result.toStdString();
}
void CQtBackend::present(CSession& s) {
    if (!qobject_cast<QApplication*>(QCoreApplication::instance()))
        throw std::logic_error("Qt backend needs QApplication");
    CCommandModel model(s, this);
    QDialog dialog;
    dialog.setWindowTitle("LO6RS Object Graph");
    dialog.resize(700, 460);
    auto* layout_ptr = new QVBoxLayout(&dialog);
    auto* title_ptr = new QLabel(&dialog);
    layout_ptr->addWidget(title_ptr);
    auto* panes_ptr = new QHBoxLayout;
    layout_ptr->addLayout(panes_ptr);
    auto* graph_ptr = new QListWidget(&dialog);
    panes_ptr->addWidget(graph_ptr, 1);
    auto* tree_ptr = new QTreeWidget(&dialog);
    tree_ptr->setObjectName("lo6rsProperties");
    tree_ptr->setColumnCount(2);
    tree_ptr->setHeaderLabels({"Property", "Value"});
    panes_ptr->addWidget(tree_ptr, 2);
    auto* status_ptr = new QLabel(&dialog);
    layout_ptr->addWidget(status_ptr);
    auto* command_ptr = new QLineEdit(&dialog);
    command_ptr->setPlaceholderText(qtext(CCommandModel::HELP));
    layout_ptr->addWidget(command_ptr);
    auto* buttons_ptr = new QHBoxLayout;
    layout_ptr->addLayout(buttons_ptr);
    auto refresh = [&] {
        QSignalBlocker block(tree_ptr);
        tree_ptr->clear();
        graph_ptr->clear();
        title_ptr->setText(qtext(s.inspect().classInfo().name().m_human));
        for (auto& f : s.fields()) {
            auto* item_ptr = new QTreeWidgetItem(tree_ptr);
            item_ptr->setText(0, qtext(f.m_name.m_human));
            item_ptr->setData(0, Qt::UserRole, qtext(f.m_name.m_programmatic));
            try {
                item_ptr->setText(1, qtext(s.text(f.m_name.m_programmatic)));
                if (s.editable(f.m_name.m_programmatic))
                    item_ptr->setFlags(item_ptr->flags() | Qt::ItemIsEditable);
            } catch (const std::exception&) {
                item_ptr->setText(1, "<unavailable>");
            }
        }
        for (auto& row : model.rows())
            graph_ptr->addItem(qtext(row));
    };
    auto execute = [&](std::string text) {
        auto result = model.execute(text);
        status_ptr->setText(qtext(result.m_message));
        if (!result.m_bKeepOpen) {
            dialog.accept();
            return;
        }
        refresh();
    };
    QObject::connect(
        tree_ptr, &QTreeWidget::itemChanged, &dialog, [&](QTreeWidgetItem* item_ptr, int col) {
            auto key = item_ptr->data(0, Qt::UserRole).toString().toStdString();
            QSignalBlocker block(tree_ptr);
            if (col != 1) {
                item_ptr->setText(
                    0, qtext(reflected_property(CObjectView(s.inspect()), key).name().m_human));
                return;
            }
            auto value = item_ptr->text(1).toStdString();
            try {
                s.editText(key, value);
                status_ptr->clear();
            } catch (const std::exception& e) {
                status_ptr->setText(qtext(e.what()));
            }
            try {
                item_ptr->setText(1, qtext(s.text(key)));
            } catch (const std::exception&) {
                item_ptr->setText(1, "<unavailable>");
            }
            graph_ptr->clear();
            for (auto& row : model.rows())
                graph_ptr->addItem(qtext(row));
        });
    QObject::connect(command_ptr, &QLineEdit::returnPressed, &dialog, [&] {
        auto text = command_ptr->text().toStdString();
        command_ptr->clear();
        execute(std::move(text));
    });
    for (auto [label_ptr, cmd_ptr] : {std::pair{"Back", "back"}, std::pair{"Undo", "undo"},
                                      std::pair{"Redo", "redo"}, std::pair{"Close", "quit"}}) {
        auto* button_ptr = new QPushButton(label_ptr, &dialog);
        buttons_ptr->addWidget(button_ptr);
        QObject::connect(button_ptr, &QPushButton::clicked, &dialog,
                         [&, cmd_ptr] { execute(cmd_ptr); });
    }
    refresh();
    dialog.exec();
}
} // namespace lo6rs::editor
