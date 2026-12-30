#include <QCoreApplication>
#include <QFileInfo>
#include <QString>

#include <cstdio>

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    if (argc < 2)
        return 2;

    const QString fileName = QFileInfo(QString::fromLocal8Bit(argv[argc - 1])).fileName();
    const QByteArray result = fileName.contains(QStringLiteral("Ocean"))
        ? R"({"format":{"duration":"215.5","tags":{"title":"Ocean Waves","artist":"Solaris","album":"Deep Blue","track":"1/2","lyrics":"[00:00.00]First line\n[00:10.00]Second line"}}})"
        : R"({"format":{"duration":"182.0","tags":{"title":"Night Drive","artist":"Luna","album":"Midnight","track":"2"}}})";
    return std::fwrite(result.constData(), 1, result.size(), stdout) == size_t(result.size()) ? 0 : 1;
}
