#include "backend.h"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
int main(int argc, char **argv) {
    QQuickWindow::setSceneGraphBackend(QStringLiteral("software"));
    QGuiApplication application(argc, argv);
    QTemporaryDir directory;
    QStringList results;
    int failed = 0;
    auto check = [&](bool success, QString name) {
        results.append((success ? "PASS " : "FAIL ") + name);
        if (!success) ++failed;
    };
    auto row = [](RecordModel *model, int index) {
        return model->data(model->index(index), RecordModel::RecordRole).toMap();
    };
    QString database = directory.path() + "/database.json";
    Backend backend(database);
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    const QString tomorrow = QDate::currentDate().addDays(1).toString(Qt::ISODate);
    const QString weekEnd = QDate::currentDate().addDays(7).toString(Qt::ISODate);
    check(!backend.login("admin", "wrong"), "reject incorrect password");
    check(backend.login("client", "client123") && !backend.admin(), "client login");
    QString car = row(backend.cars(), 1)["id"].toString();
    check(backend.quote(car, today, tomorrow, "Посуточный тариф") == "2500", "daily price");
    check(backend.quote(car, today, weekEnd, "Недельный тариф") == "15000", "weekly price");
    check(!backend.book(car, today, today, "Посуточный тариф"), "reject empty period");
    check(!backend.addCar("Test", "Car", "TEST", "1000"), "client cannot add car");
    check(!backend.exportData(directory.path()+"/denied.json"), "client cannot export database");
    check(backend.book(car, today, weekEnd, "Недельный тариф"), "create rental");
    QString rental = row(backend.rentals(), 0)["id"].toString();
    check(!backend.book(car, today, tomorrow, "Посуточный тариф"), "reject overlapping reservation");
    check(!backend.transition(rental, "Выдать", ""), "client cannot issue car");
    check(backend.registerUser("second", "secret123"), "register second client");
    check(!backend.registerUser("SECOND", "secret123"), "reject duplicate login");
    backend.logout();
    check(backend.login("second", "secret123") && backend.rentals()->rowCount()==0, "isolate client rentals");
    check(!backend.transition(rental, "Отменить", ""), "deny other client cancellation");
    backend.logout();
    check(backend.login("admin", "admin123"), "admin login");
    check(backend.transition(rental, "Выдать", ""), "issue car");
    check(row(backend.cars(),1)["status"] == "В аренде", "observer updates car status");
    check(!backend.transition(rental, "Вернуть", tomorrow), "reject future return");
    check(backend.transition(rental, "Вернуть", today), "return car");
    check(row(backend.cars(),1)["status"] == "Свободен", "observer releases car");
    check(!backend.transition(rental, "Вернуть", today), "reject repeated return");
    check(backend.summary().contains("15000"), "income includes completed rental");
    check(backend.removeCar(car), "archive car with rental history");
    check(backend.addCar("Test", "Model", "TEST", "1000"), "admin adds car");
    QString added = row(backend.cars(),2)["id"].toString();
    check(backend.removeCar(added), "admin deletes unused car");
    backend.filter("Toyota", "Все", "");
    check(backend.cars()->rowCount()==1, "brand search");
    backend.filter("client", "Все", today);
    check(backend.rentals()->rowCount()==1, "client and date search");
    backend.filter("", "Все", "");
    QString exported = directory.path()+"/export.json";
    check(backend.exportData(exported), "export JSON");
    check(backend.importData(exported), "import JSON round trip");
    QString error;
    JsonRepository repository{exported};
    auto imported = repository.load(&error);
    auto rentals = imported["rentals"].toArray();
    auto overdue = rentals[0].toObject();
    overdue["start"] = QDate::currentDate().addDays(-9).toString(Qt::ISODate);
    overdue["end"] = QDate::currentDate().addDays(-2).toString(Qt::ISODate);
    overdue["status"] = "В аренде";
    overdue.remove("returned");
    rentals[0] = overdue;
    imported["rentals"] = rentals;
    repository.save(imported,&error);
    check(backend.importData(exported), "load overdue fixture");
    check(backend.transition(rental,"Вернуть",today), "return overdue rental");
    check(row(backend.rentals(),0)["fine"].toInt()==10000, "two-day fine equals 10000");
    check(backend.summary().contains("25000"), "income includes fine");
    auto invalid = imported;
    rentals = invalid["rentals"].toArray();
    overdue["carId"] = "missing";
    rentals[0] = overdue;
    invalid["rentals"] = rentals;
    repository.save(invalid,&error);
    check(!backend.importData(exported), "reject broken reference");
    check(backend.summary().contains("25000"), "failed import preserves state");
    QFile malformed(exported);
    malformed.open(QIODevice::WriteOnly); malformed.write("{broken"); malformed.close();
    check(!backend.importData(exported), "reject malformed JSON");
    Backend restored(database);
    check(restored.login("client","client123") && restored.rentals()->rowCount()==1, "restore persisted rentals");
    check(row(restored.rentals(),0)["fine"].toInt()==10000, "restore fine");
    check(restored.clients()->rowCount() == 0, "client directory is admin-only");
    check(!restored.bookForClient(car, today, tomorrow, "Посуточный тариф", "foreign"),
          "client cannot book on behalf of another account");
    check(backend.clients()->rowCount() == 2 && row(backend.clients(), 1)["name"] == "second",
          "admin client selector lists registered clients");
    check(!backend.bookForClient(car, today, tomorrow, "Посуточный тариф", ""),
          "reject admin order without client");
    const QString secondId = backend.clients()->idAt(1);
    check(backend.bookForClient(car, today, tomorrow, "Посуточный тариф", secondId),
          "admin books for a registered client");
    const QDate now = QDate::currentDate();
    const QString following = now.addDays(2).toString(Qt::ISODate);
    check(backend.bookForClient(car, tomorrow, following, "Посуточный тариф", secondId),
          "adjacent bookings accepted for the same car");
    check(backend.login("second", "secret123") && backend.rentals()->rowCount() == 2,
          "admin bookings appear in the recipient account");
    check(backend.login("admin", "admin123") && backend.exportData(exported),
          "admin can export delegated bookings");
    auto duplicate = repository.load(&error);
    auto entries = duplicate["rentals"].toArray();
    for (int i = 1; i < entries.size(); ++i) {
        auto entry = entries.at(i).toObject();
        entry["status"] = "В аренде";
        entries.replace(i, entry);
    }
    duplicate["rentals"] = entries;
    repository.save(duplicate, &error);
    check(!backend.importData(exported) && backend.message().contains("несколько незавершённых"),
          "reject two active issues even with disjoint planned dates");
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("agency", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    auto *root = engine.rootObjects().value(0);
    check(root != nullptr, "load the desktop QML interface");
    if (root) {
        auto *selector = root->findChild<QObject*>("rentalClient");
        auto *startField = root->findChild<QObject*>("bookingStart");
        auto *endField = root->findChild<QObject*>("bookingEnd");
        auto *confirmButton = root->findChild<QObject*>("confirmBooking");
        check(selector && selector->property("count").toInt() == 2,
              "admin client selector renders two registered clients");
        if (selector && startField && endField && confirmButton) {
            root->setProperty("selectedCar", row(backend.cars(), 0)["id"]);
            selector->setProperty("currentIndex", 1);
            startField->setProperty("text", today);
            endField->setProperty("text", tomorrow);
            check(selector->property("currentText").toString() == "second",
                  "client selector displays the selected account");
            bool invoked = QMetaObject::invokeMethod(confirmButton, "clicked", Qt::DirectConnection);
            check(invoked && backend.login("second", "secret123") && backend.rentals()->rowCount() == 3,
                  "QML booking action assigns the selected registered client");
        } else check(false, "find the booking controls by name");
        root->setProperty("visible", false);
    }
    results.append(QString("TOTAL %1; FAILED %2").arg(results.size()).arg(failed));
    QFile log(QCoreApplication::applicationDirPath()+"/verification-results.txt");
    if (log.open(QIODevice::WriteOnly)) log.write(results.join('\n').toUtf8());
    return failed ? 1 : 0;
}
