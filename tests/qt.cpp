#include <lorrs/backends/qt.hpp>
#include <QApplication>
#include <QDialog>
#include <QTimer>
#include <QTreeWidget>
struct Sample:lorrs::CObject {int value=10;LORRS_DECLARE_CLASS(Sample,lorrs::CObject);};
LORRS_BEGIN_CLASS(Sample,"Sample") LORRS_PROPERTY(value,"Value",lorrs::integer_type<int>(0,100)); LORRS_END_CLASS()
int main(int argc,char** argv){QApplication app(argc,argv);Sample s;lorrs::editor::Session session;session.select(s);lorrs::editor::QtBackend backend;
    bool edited=false;QTimer::singleShot(0,[&]{auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog)return;auto* tree=dialog->findChild<QTreeWidget*>("lorrsProperties");if(tree&&tree->topLevelItemCount()==1){tree->topLevelItem(0)->setText(1,"42");edited=s.value==42;}dialog->accept();});
    QTimer::singleShot(2000,&app,&QApplication::closeAllWindows);session.present(backend);return edited&&s.value==42?0:1;
}
