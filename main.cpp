#include "upgradetool.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    UpgradeTool w;
    w.show();
    return a.exec();
}
