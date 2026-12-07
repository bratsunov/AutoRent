#pragma once
#include <QtCore>
#include <QAbstractListModel>
struct User {
    QString id, name, role, salt, hash;
    static User fromJson(const QJsonObject &data);
    bool matches(const QString &login, const QString &password) const;
};
struct Car {
    QString id, brand, model, plate;
    qint64 dailyRate;
    bool archived = false;
    QString image;
    static Car fromJson(const QJsonObject &data);
    QJsonObject toJson() const;
};
struct Rental {
    QString id, carId, userId;
    QDate start, end;
    QString status;
    static Rental fromJson(const QJsonObject &data);
    bool isLive() const;
    bool overlaps(QDate first, QDate last) const;
};
class PricingStrategy {
    public: virtual ~PricingStrategy()=default;
    virtual qint64 calculate(int days,qint64 rate) const=0;
};
class DailyPricing : public PricingStrategy {
    public: qint64 calculate(int d,qint64 r) const override {
        return d*r;
    }
};
class WeeklyPricing : public PricingStrategy {
    public: qint64 calculate(int d,qint64 r) const override {
        return (d/7)*r*6+(d%7)*r;
    }
};
// Третья стратегия расчёта: штраф за просрочку (двойной суточный тариф за каждый день)
class FinePricing : public PricingStrategy {
    public: qint64 calculate(int d,qint64 r) const override {
        return qMax(0,d)*r*2;
    }
};
struct Fine {
    static qint64 calculate(QDate due, QDate returned, qint64 rate) {
        const FinePricing strategy;
        return strategy.calculate(int(qMax<qint64>(0, due.daysTo(returned))), rate);
    }
};
class ReportManager {
    public:
    static qint64 income(const QJsonArray &rentals);
    static int currentLoad(const QJsonArray &cars);
    // Отчёт по каждому автомобилю за период [from; to] включительно
    static QJsonArray carReport(const QJsonArray &cars,const QJsonArray &rentals,QDate from,QDate to);
    static qint64 totalIncome(const QJsonArray &report);
    static int totalLoad(const QJsonArray &report,int periodDays);
};
// Паттерн Observer: наблюдатели реагируют на изменение статуса аренды
class RentalObserver {
    public: virtual ~RentalObserver()=default;
    virtual void rentalChanged(const QJsonObject &rental,QJsonObject &state)=0;
};
class RentalSubject {
    public:
    void attach(RentalObserver *observer) { observers.append(observer); }
    void notify(const QJsonObject &rental,QJsonObject &state) {
        for (auto *observer : observers) observer->rentalChanged(rental,state);
    }
    private: QList<RentalObserver*> observers;
};
// Обновляет статус автомобиля при выдаче и возврате
class CarStatusObserver : public RentalObserver {
    public:
    void rentalChanged(const QJsonObject &rental,QJsonObject &state) override;
    static void syncAll(QJsonObject &state);
};
class JsonRepository {
    public: QString path;
    QJsonObject load(QString *error) const;
    bool save(const QJsonObject &data,QString *error) const;
};
class RecordModel : public QAbstractListModel {
    Q_OBJECT
public:  enum {
        RecordRole = Qt::UserRole + 1, NameRole
    };
    using QAbstractListModel::QAbstractListModel;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override {
        return parent.isValid()?0:rows.size();
    }
    QVariant data(const QModelIndex &i,int role) const override {
        if (!i.isValid() || i.row() >= rows.size()) return {};
        const auto record = rows.at(i.row()).toObject();
        if (role == RecordRole) return record.toVariantMap();
        if (role == NameRole) return record.value("name").toString();
        return {};
    }
    QHash<int,QByteArray> roleNames() const override {
        return {{RecordRole, "record"}, {NameRole, "name"}};
    }
    Q_INVOKABLE QString idAt(int index) const {
        if (index < 0 || index >= rows.size()) return {};
        return rows.at(index).toObject().value("id").toString();
    }
    void replace(QJsonArray a) {
        if (rows == a) return;
        beginResetModel();
        rows=a;
        endResetModel();
    }
    private: QJsonArray rows;
};
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString userName READ userName NOTIFY changed)
    Q_PROPERTY(bool admin READ admin NOTIFY changed)
    Q_PROPERTY(bool loggedIn READ loggedIn NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    Q_PROPERTY(RecordModel* cars READ cars CONSTANT)
    Q_PROPERTY(RecordModel* rentals READ rentals CONSTANT)
    Q_PROPERTY(RecordModel* clients READ clients CONSTANT)
    Q_PROPERTY(RecordModel* report READ report CONSTANT)
    Q_PROPERTY(QString reportText READ reportText NOTIFY changed)
    Q_PROPERTY(QVariantMap reportTotals READ reportTotals NOTIFY changed)

public:
    explicit Backend(QString path = {}, QObject *parent = nullptr);
    QString userName() const {
        return current.value("name").toString();
    }
    bool admin() const {
        return current.value("role")=="admin";
    }
    bool loggedIn() const {
        return !current.isEmpty();
    }
    QString message() const {
        return notice;
    }
    QString summary() const;
    RecordModel* cars() {
        return &carModel;
    }
    RecordModel* rentals() {
        return &rentalModel;
    }
    RecordModel* clients() { return &clientModel; }
    RecordModel* report() { return &reportModel; }
    QString reportText() const { return reportSummary; }
    QVariantMap reportTotals() const { return totals; }
    Q_INVOKABLE bool buildReport(QString from,QString to);
    Q_INVOKABLE bool login(QString name,QString password);
    Q_INVOKABLE bool registerUser(QString name,QString password);
    Q_INVOKABLE void logout();
    Q_INVOKABLE void clearMessage() { notice.clear(); emit changed(); }
    Q_INVOKABLE void filter(QString text,QString status,QString date);
    Q_INVOKABLE bool addCar(QString brand,QString model,QString plate,QString rate);
    Q_INVOKABLE bool addCar(QString brand,QString model,QString plate,QString rate,QString imagePath);
    Q_INVOKABLE bool removeCar(QString id);
    Q_INVOKABLE QString quote(QString car,QString start,QString end,QString tariff) const;
    Q_INVOKABLE QString quoteDetails(QString car,QString start,QString end,QString tariff) const;
    Q_INVOKABLE bool book(QString car,QString start,QString end,QString tariff);
    Q_INVOKABLE bool bookForClient(QString car, QString start, QString end, QString tariff, QString clientId);
    Q_INVOKABLE bool transition(QString id,QString action,QString returned);
    Q_INVOKABLE bool exportData(QString path);
    Q_INVOKABLE bool importData(QString path);
    signals: void changed();
    void rentalsChanged();
    private:
    JsonRepository repository;
    QJsonObject state,current;
    RecordModel carModel, rentalModel, clientModel, reportModel;
    RentalSubject rentalSubject;
    CarStatusObserver carStatusObserver;
    QString reportSummary;
    QVariantMap totals;
    QString imageUrl(const QString &name) const;
    bool createBooking(QString car, QString start, QString end, QString tariff, QString ownerId);
    QString notice,search,statusFilter,dateFilter;
    bool commit(QJsonObject next,QString success);
    bool fail(QString error);
    void refresh();
    QJsonObject find(QString array,QString id) const;
    bool available(QString car,QDate start,QDate end) const;
};
