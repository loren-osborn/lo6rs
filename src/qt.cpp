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
    auto* layout = new QVBoxLayout(&dialog);
    auto* title = new QLabel(&dialog);
    layout->addWidget(title);
    auto* panes = new QHBoxLayout;
    layout->addLayout(panes);
    auto* graph = new QListWidget(&dialog);
    panes->addWidget(graph, 1);
    auto* tree = new QTreeWidget(&dialog);
    tree->setObjectName("lo6rsProperties");
    tree->setColumnCount(2);
    tree->setHeaderLabels({"Property", "Value"});
    panes->addWidget(tree, 2);
    auto* status = new QLabel(&dialog);
    layout->addWidget(status);
    auto* command = new QLineEdit(&dialog);
    command->setPlaceholderText(qtext(CCommandModel::HELP));
    layout->addWidget(command);
    auto* buttons = new QHBoxLayout;
    layout->addLayout(buttons);
    auto refresh = [&] {
        QSignalBlocker block(tree);
        tree->clear();
        graph->clear();
        title->setText(qtext(s.inspect().classInfo().name().m_human));
        for (auto& f : s.fields()) {
            auto* item = new QTreeWidgetItem(tree);
            item->setText(0, qtext(f.m_name.m_human));
            item->setData(0, Qt::UserRole, qtext(f.m_name.m_programmatic));
            try {
                item->setText(1, qtext(s.text(f.m_name.m_programmatic)));
                if (s.editable(f.m_name.m_programmatic))
                    item->setFlags(item->flags() | Qt::ItemIsEditable);
            } catch (const std::exception&) {
                item->setText(1, "<unavailable>");
            }
        }
        for (auto& row : model.rows())
            graph->addItem(qtext(row));
    };
    auto execute = [&](std::string text) {
        auto result = model.execute(text);
        status->setText(qtext(result.m_message));
        if (!result.m_bKeepOpen) {
            dialog.accept();
            return;
        }
        refresh();
    };
    QObject::connect(tree, &QTreeWidget::itemChanged, &dialog, [&](QTreeWidgetItem* item, int col) {
        auto key = item->data(0, Qt::UserRole).toString().toStdString();
        QSignalBlocker block(tree);
        if (col != 1) {
            item->setText(0, qtext(reflected_property(CObjectView(s.inspect()), key).name().m_human));
            return;
        }
        auto value = item->text(1).toStdString();
        try {
            s.editText(key, value);
            status->clear();
        } catch (const std::exception& e) {
            status->setText(qtext(e.what()));
        }
        try {
            item->setText(1, qtext(s.text(key)));
        } catch (const std::exception&) {
            item->setText(1, "<unavailable>");
        }
        graph->clear();
        for (auto& row : model.rows())
            graph->addItem(qtext(row));
    });
    QObject::connect(command, &QLineEdit::returnPressed, &dialog, [&] {
        auto text = command->text().toStdString();
        command->clear();
        execute(std::move(text));
    });
    for (auto [label, cmd] : {std::pair{"Back", "back"}, std::pair{"Undo", "undo"},
                              std::pair{"Redo", "redo"}, std::pair{"Close", "quit"}}) {
        auto* button = new QPushButton(label, &dialog);
        buttons->addWidget(button);
        QObject::connect(button, &QPushButton::clicked, &dialog, [&, cmd] { execute(cmd); });
    }
    refresh();
    dialog.exec();
}
} // namespace lo6rs::editor
