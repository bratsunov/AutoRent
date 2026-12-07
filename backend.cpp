#include "backend.h"
#include <QImage>
#include <QImageReader>
#include <QUrl>
namespace {
    QString id() {
        return QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    QString digest(QString password,QString salt) {
        return QString::fromLatin1(QCryptographicHash::hash((salt+password).toUtf8(),QCryptographicHash::Sha256).toHex());
    }
    QJsonObject user(QString name,QString pass,QString role) {
        QString salt=id();
        return {
           {
                "id",id()
            }
            , {
                "name",name
            }
            , {
                "role",role
            }
            , {
                "salt",salt
            }
            , {
                "hash",digest(pass,salt)
            }
        };
    }
    QString localPath(QString p) {
        return p.startsWith("file:")?QUrl(p).toLocalFile():p;
    }
}

User User::fromJson(const QJsonObject &data) {
    return {data["id"].toString(), data["name"].toString(), data["role"].toString(),
            data["salt"].toString(), data["hash"].toString()};
}

bool User::matches(const QString &login, const QString &password) const {
    return name == login.trimmed() && hash == digest(password, salt);
}

Car Car::fromJson(const QJsonObject &data) {
    return {data["id"].toString(), data["brand"].toString(), data["model"].toString(),
            data["plate"].toString(), data["rate"].toInt(), data["archived"].toBool(false),
            data["image"].toString()};
}

QJsonObject Car::toJson() const {
    return {{"id", id}, {"brand", brand}, {"model", model}, {"plate", plate},
            {"rate", double(dailyRate)}, {"archived", archived}, {"image", image}};
}

Rental Rental::fromJson(const QJsonObject &data) {
    return {data["id"].toString(), data["carId"].toString(), data["userId"].toString(),
            QDate::fromString(data["start"].toString(), Qt::ISODate),
            QDate::fromString(data["end"].toString(), Qt::ISODate),
            data["status"].toString()};
}

bool Rental::isLive() const {
    return status == "Заказ" || status == "В аренде";
}

bool Rental::overlaps(QDate first, QDate last) const {
    return first < end && last > start;
}

qint64 ReportManager::income(const QJsonArray &rs) {
    qint64 total=0;
    for(auto v:rs) {
        auto r=v.toObject();
        if(r["status"]=="Завершена")total+=qint64(r["amount"].toDouble()+r["fine"].toDouble());
    }
    return total;
}
int ReportManager::currentLoad(const QJsonArray &cars) {
    int total=0,busy=0;
    for(auto v:cars) {
        auto c=v.toObject();
        if(c["archived"].toBool(false))continue;
        ++total;
        if(c["status"].toString()=="В аренде")++busy;
    }
    return total?100*busy/total:0;
}
QJsonArray ReportManager::carReport(const QJsonArray &cars,const QJsonArray &rentals,QDate from,QDate to) {
    QJsonArray result;
    const int period=int(from.daysTo(to))+1;
    for(auto cv:cars) {
        const auto c=cv.toObject();
        if(c["archived"].toBool(false))continue;
        int count=0;
        qint64 days=0,income=0;
        for(auto rv:rentals) {
            const auto r=rv.toObject();
            if(r["carId"].toString()!=c["id"].toString())continue;
            const QString status=r["status"].toString();
            if(status!="В аренде"&&status!="Завершена")continue;
            const QDate start=QDate::fromString(r["start"].toString(),Qt::ISODate);
            QDate endEx=QDate::fromString(r["end"].toString(),Qt::ISODate);
            QDate returned=QDate::fromString(r["returned"].toString(),Qt::ISODate);
            if(status=="Завершена"&&returned.isValid())endEx=returned;
            if(endEx<=start)endEx=start.addDays(1);
            const QDate first=qMax(start,from),last=qMin(endEx,to.addDays(1));
            const qint64 overlap=qMax<qint64>(0,first.daysTo(last));
            if(overlap>0) { ++count; days+=overlap; }
            if(status=="Завершена"&&endEx>=from&&endEx<=to)
                income+=qint64(r["amount"].toDouble()+r["fine"].toDouble());
        }
        result.append(QJsonObject {
            {"id",c["id"]},
            {"name",c["brand"].toString()+" "+c["model"].toString()},
            {"plate",c["plate"]},
            {"rentals",count},
            {"days",double(days)},
            {"income",double(income)},
            {"load",period>0?int(qMin<qint64>(100,100*days/period)):0}
        });
    }
    return result;
}
qint64 ReportManager::totalIncome(const QJsonArray &report) {
    qint64 total=0;
    for(auto v:report)total+=qint64(v.toObject()["income"].toDouble());
    return total;
}
int ReportManager::totalLoad(const QJsonArray &report,int periodDays) {
    if(report.isEmpty()||periodDays<1)return 0;
    qint64 days=0;
    for(auto v:report)days+=qint64(v.toObject()["days"].toDouble());
    return int(qMin<qint64>(100,100*days/(qint64(report.size())*periodDays)));
}
namespace {
    void syncCar(QJsonObject &state,const QString &carId) {
        QString status="Свободен";
        for(auto v:state["rentals"].toArray()) {
            const auto r=v.toObject();
            if(r["carId"].toString()==carId&&r["status"].toString()=="В аренде") { status="В аренде"; break; }
        }
        QJsonArray cars=state["cars"].toArray();
        for(int i=0;i<cars.size();++i) {
            auto c=cars[i].toObject();
            if(c["id"].toString()!=carId)continue;
            c["status"]=status;
            cars[i]=c;
        }
        state["cars"]=cars;
    }
}
namespace {
    // Фото стартовых автомобилей встроены в приложение (qrc)
    const QMap<QString,QString> &defaultPhotos() {
        static const QMap<QString,QString> photos {
            {"Toyota Camry","qrc:/camry.jpg"},{"Kia Rio","qrc:/rio.jpg"},{"Skoda Octavia","qrc:/octavia.jpg"}
        };
        return photos;
    }
    void applyDefaultPhotos(QJsonObject &state) {
        if(!state.contains("cars"))return;
        QJsonArray cars=state["cars"].toArray();
        for(int i=0;i<cars.size();++i) {
            auto c=cars[i].toObject();
            const QString key=c["brand"].toString()+" "+c["model"].toString();
            if(c["image"].toString().isEmpty()&&defaultPhotos().contains(key)) {
                c["image"]=defaultPhotos().value(key);
                cars[i]=c;
            }
        }
        state["cars"]=cars;
    }
}
void CarStatusObserver::rentalChanged(const QJsonObject &rental,QJsonObject &state) {
    syncCar(state,rental["carId"].toString());
}
void CarStatusObserver::syncAll(QJsonObject &state) {
    for(auto v:state["cars"].toArray())syncCar(state,v.toObject()["id"].toString());
}
QJsonObject JsonRepository::load(QString *error) const {
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly)) {
        *error=f.errorString();
        return {
        };
    }
    QJsonParseError e;
    auto d=QJsonDocument::fromJson(f.readAll(),&e);
    if(e.error||!d.isObject()) {
        *error="Некорректный JSON";
        return {
        };
    }
    return d.object();
}
bool JsonRepository::save(const QJsonObject &data,QString *error) const {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if(!f.open(QIODevice::WriteOnly)) {
        *error=f.errorString();
        return false;
    }
    auto bytes=QJsonDocument(data).toJson();
    if(f.write(bytes)!=bytes.size()||!f.commit()) {
        *error=f.errorString();
        return false;
    }
    return true;
}
Backend::Backend(QString path,QObject *parent):QObject(parent) {
    repository.path=path.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/agency.json":path;
    connect(this,&Backend::rentalsChanged,this,&Backend::refresh);
    if(QFile::exists(repository.path)) {
        QString e;
        state=repository.load(&e);
        if(!e.isEmpty())notice=e;
    }
    else {
        QJsonArray cs;
        for(auto b:QStringList {
            "Toyota|Camry|А123АА154|4500","Kia|Rio|В456ВВ154|2500","Skoda|Octavia|Е789ЕЕ154|3500"
        }
        ) {
            auto s=b.split('|');
            cs.append(QJsonObject {
               {
                    "id",id()
                }
                , {
                    "brand",s[0]
                }
                , {
                    "model",s[1]
                }
                , {
                    "plate",s[2]
                }
                , {
                    "rate",s[3].toInt()
                }
            }
            );
        }
        state= {
           {
                "version",1
            }
            , {
                "users",QJsonArray {
                    user("admin","admin123","admin"),user("client","client123","client")
                }
            }
            , {
                "cars",cs
            }
            , {
                "rentals",QJsonArray {
                }
            }
        };
            QString e;
            if(!repository.save(state,&e))notice=e;
        }
        applyDefaultPhotos(state);
        rentalSubject.attach(&carStatusObserver);
        CarStatusObserver::syncAll(state);
        refresh();
    }
    bool Backend::fail(QString e) {
        notice=e;
        emit changed();
        return false;
    }
    bool Backend::commit(QJsonObject next,QString success) {
        if(state["version"]!=1)return fail("Хранилище повреждено. Восстановите резервную копию файла agency.json.");
        QString e;
        if(!repository.save(next,&e))return fail("Ошибка сохранения: "+e);
        state=next;
        notice=success;
        emit rentalsChanged();
        emit changed();
        return true;
    }
    QJsonObject Backend::find(QString a,QString key)const {
        for(auto v:state[a].toArray())if(v.toObject()["id"]==key)return v.toObject();
        return {
        };
    }
    bool Backend::login(QString name,QString password) {
        for(auto v:state["users"].toArray()) {
            auto u=v.toObject();
            if (User::fromJson(u).matches(name, password)) {
                current=u;
                notice.clear();
                refresh();
                emit changed();
                return true;
            }
        }
        return fail("Неверное имя или пароль");
    }
    bool Backend::registerUser(QString name,QString pass) {
        name=name.trimmed();
        if(name.size()<3||pass.size()<6)return fail("Имя от 3 символов, пароль от 6 символов");
        for(auto v:state["users"].toArray())if(v.toObject()["name"].toString().compare(name,Qt::CaseInsensitive)==0)return fail("Имя уже занято");
        auto next=state;
        auto us=next["users"].toArray();
        us.append(user(name,pass,"client"));
        next["users"]=us;
        return commit(next,"Пользователь создан. Выполните вход.");
    }
    void Backend::logout() {
        current= {
        };
        reportModel.replace({});
        reportSummary.clear();
        totals.clear();
        notice.clear();
        refresh();
        emit changed();
    }
    void Backend::filter(QString t,QString s,QString d) {
        search=t;
        statusFilter=s;
        dateFilter=d;
        refresh();
    }
    QString Backend::summary()const {
        const QJsonArray cars=state["cars"].toArray();
        int count=0,busy=0;
        for(auto v:cars) {
            const auto c=v.toObject();
            if(c["archived"].toBool(false))continue;
            ++count;
            if(c["status"].toString()=="В аренде")++busy;
        }
        return QString("Автомобилей: %1   •   В аренде: %2   •   Загрузка: %3%   •   Доход за всё время: %4 ₽").arg(count).arg(busy).arg(ReportManager::currentLoad(cars)).arg(ReportManager::income(state["rentals"].toArray()));
    }
    void Backend::refresh() {
        QJsonArray cs, rs, clients;
        if (admin()) {
            for (const auto value : state["users"].toArray()) {
                const User user = User::fromJson(value.toObject());
                if (user.role == "client")
                    clients.append(QJsonObject{{"id", user.id}, {"name", user.name}});
            }
        }
        clientModel.replace(clients);
        if(loggedIn()) {
            for(auto v:state["cars"].toArray()) {
                auto c=v.toObject();
                if(c["archived"].toBool(false))continue;
                QString status=c["status"].toString();
                if(status.isEmpty())status="Свободен";
                c["status"]=status;
                c["imageUrl"]=imageUrl(c["image"].toString());
                if((search.isEmpty()||(c["brand"].toString()+" "+c["model"].toString()).contains(search,Qt::CaseInsensitive))&&(statusFilter=="Все"||statusFilter.isEmpty()||status==statusFilter))cs.append(c);
            }
            for(auto v:state["rentals"].toArray()) {
                auto r=v.toObject();
                if(!admin()&&r["userId"]!=current["id"])continue;
                auto c=find("cars",r["carId"].toString());
                auto u=find("users",r["userId"].toString());
                r["car"]=c["brand"].toString()+" "+c["model"].toString();
                r["client"]=u["name"];
                r["imageUrl"]=imageUrl(c["image"].toString());
                if(r["tariff"].toString()=="Недельный тариф") {
                    const qint64 regular=QDate::fromString(r["start"].toString(),Qt::ISODate).daysTo(QDate::fromString(r["end"].toString(),Qt::ISODate))*qint64(c["rate"].toDouble());
                    r["saving"]=double(qMax<qint64>(0,regular-qint64(r["amount"].toDouble())));
                }
                if(!search.isEmpty()&&!(r["car"].toString()+" "+r["client"].toString()).contains(search,Qt::CaseInsensitive))continue;
                if (!dateFilter.isEmpty()) {
                    const auto date = QDate::fromString(dateFilter, Qt::ISODate);
                    if (!date.isValid() || !Rental::fromJson(r).overlaps(date, date.addDays(1))) continue;
                }
                rs.append(r);
            }
        }
        carModel.replace(cs);
        rentalModel.replace(rs);
        emit changed();
    }
    QString Backend::imageUrl(const QString &name) const {
        if(name.isEmpty())return {};
        if(name.startsWith("qrc:"))return name;
        const QString path=QFileInfo(repository.path).absolutePath()+"/images/"+name;
        return QFile::exists(path)?QUrl::fromLocalFile(path).toString():QString();
    }
    bool Backend::addCar(QString b,QString m,QString p,QString rate) {
        return addCar(b,m,p,rate,QString());
    }
    bool Backend::addCar(QString b,QString m,QString p,QString rate,QString imagePath) {
        bool ok;
        int n=rate.toInt(&ok);
        if(!admin())return fail("Нужны права администратора");
        if(b.trimmed().isEmpty()||m.trimmed().isEmpty()||p.trimmed().isEmpty()||!ok||n<1||n>1000000)return fail("Заполните поля, тариф от 1 до 1000000 ₽");
        for(auto v:state["cars"].toArray())if(!v.toObject()["archived"].toBool(false)&&v.toObject()["plate"].toString().compare(p.trimmed(),Qt::CaseInsensitive)==0)return fail("Госномер уже используется действующим автомобилем");
        auto next=state;
        auto a=next["cars"].toArray();
        const QString carId=id();
        QString imageName;
        if(!imagePath.trimmed().isEmpty()) {
            const QFileInfo source(localPath(imagePath));
            if(!source.isFile())return fail("Файл фото не найден");
            if(source.size()>5*1024*1024)return fail("Размер фото не должен превышать 5 МБ");
            // Формат определяется по содержимому, а не по расширению (WebP часто сохраняют как .jpg)
            QImageReader reader(source.absoluteFilePath());
            reader.setAutoDetectImageFormat(true);
            reader.setAutoTransform(true);
            const QImage image=reader.read();
            if(image.isNull())return fail("Не удалось прочитать изображение (поддерживаются JPG и PNG; WebP, переименованный в JPG, не подойдёт): "+reader.errorString());
            const QString dir=QFileInfo(repository.path).absolutePath()+"/images";
            QDir().mkpath(dir);
            imageName=carId+".png";
            if(!image.save(dir+"/"+imageName,"PNG"))return fail("Не удалось сохранить фото");
        }
        a.append(Car{carId, b.trimmed(), m.trimmed(), p.trimmed(), n, false, imageName}.toJson());
        next["cars"]=a;
        return commit(next,"Автомобиль добавлен");
    }
    bool Backend::removeCar(QString key) {
        if(!admin())return fail("Нужны права администратора");
    for(auto v:state["rentals"].toArray())if(v.toObject()["carId"]==key && (v.toObject()["status"]=="Заказ" || v.toObject()["status"]=="В аренде"))return fail("Нельзя удалить автомобиль с незавершённой арендой");
        auto next=state;
        QJsonArray a;
    bool found=false;
    for(auto v:state["cars"].toArray()) {
        auto c=v.toObject();
        if(c["id"]==key) { c["archived"]=true; found=true; }
        a.append(c);
    }
    if(!found)return fail("Автомобиль не найден");
        next["cars"]=a;
    return commit(next,"Автомобиль удалён из автопарка. История аренд сохранена");
    }
    bool Backend::available(QString key,QDate s,QDate e)const {
        for(auto v:state["rentals"].toArray()) {
            const auto rental = Rental::fromJson(v.toObject());
            if (rental.carId == key && rental.isLive() && rental.overlaps(s, e)) return false;
        }
        return true;
    }
    QString Backend::quote(QString key,QString s,QString e,QString tariff)const {
        const Car car = Car::fromJson(find("cars", key));
        auto start=QDate::fromString(s,Qt::ISODate),end=QDate::fromString(e,Qt::ISODate);
        const qint64 days = start.daysTo(end);
        if(car.id.isEmpty()||find("cars",key)["archived"].toBool(false)||!start.isValid()||!end.isValid()||days<1||days>3650||start<QDate::currentDate())return "Автомобиль недоступен или проверьте даты";
        const bool weekly = tariff=="Недельный тариф" || tariff=="Неделя";
        const bool daily = tariff=="Посуточный тариф" || tariff=="День";
        if(!daily && !weekly)return "Неизвестный тариф";
        if(weekly && days%7!=0)return "Для недельного тарифа выберите срок, кратный 7 дням";
        DailyPricing d;
        WeeklyPricing w;
        const PricingStrategy &strategy=weekly?static_cast<const PricingStrategy&>(w):d;
        return QString::number(strategy.calculate(int(days), car.dailyRate));
    }
    QString Backend::quoteDetails(QString key,QString s,QString e,QString tariff)const {
        const QString amountText=quote(key,s,e,tariff);
        bool ok=false;
        const qint64 amount=amountText.toLongLong(&ok);
        if(!ok)return amountText;
        const bool weekly=tariff=="Недельный тариф" || tariff=="Неделя";
        if(!weekly)return QString("%1 ₽").arg(amount);
        const Car car=Car::fromJson(find("cars",key));
        const QDate start=QDate::fromString(s,Qt::ISODate), end=QDate::fromString(e,Qt::ISODate);
        const qint64 regular=start.daysTo(end)*car.dailyRate;
        return QString("%1 ₽ (выгода %2 ₽)").arg(amount).arg(qMax<qint64>(0,regular-amount));
    }
    bool Backend::book(QString key,QString s,QString e,QString tariff) {
        if (!loggedIn()) return fail("Войдите в систему");
        return createBooking(key, s, e, tariff, current["id"].toString());
    }

    bool Backend::bookForClient(QString key, QString s, QString e, QString tariff, QString clientId) {
        if (!admin()) return fail("Нужны права администратора");
        const User client = User::fromJson(find("users", clientId));
        if (client.role != "client") return fail("Выберите зарегистрированного клиента");
        return createBooking(key, s, e, tariff, client.id);
    }

    bool Backend::createBooking(QString key, QString s, QString e, QString tariff, QString ownerId) {
        bool ok;
        const QString calculation = quote(key, s, e, tariff);
        const auto amount = calculation.toLongLong(&ok);
        if (!ok) return fail(calculation);
        if(!available(key,QDate::fromString(s,Qt::ISODate),QDate::fromString(e,Qt::ISODate)))return fail("Автомобиль занят в выбранные даты");
        auto next=state;
        auto a=next["rentals"].toArray();
        a.append(QJsonObject {
           {
                "id",id()
            }
            , {
                "carId",key
            }
            , {
                "userId",ownerId
            }
            , {
                "start",s
            }
            , {
                "end",e
            }
            , {
                "tariff",tariff
            }
            , {
                "amount",double(amount)
            }
            , {
                "fine",0
            }
            , {
                "status","Заказ"
            }
        }
        );
        next["rentals"]=a;
        return commit(next,"Заказ создан");
    }
    bool Backend::transition(QString key,QString action,QString returned) {
        auto a=state["rentals"].toArray();
        for(int i=0;i<a.size();++i) {
            auto r=a[i].toObject();
            if(r["id"]!=key)continue;
            if(!loggedIn()||(!admin()&&r["userId"]!=current["id"]))return fail("Доступ запрещён");
            if(action=="Отменить"&&r["status"]=="Заказ")r["status"]="Отменена";
            else if(action=="Выдать"&&admin()&&r["status"]=="Заказ") {
                auto today=QDate::currentDate();
                if(today<QDate::fromString(r["start"].toString(),Qt::ISODate)||today>=QDate::fromString(r["end"].toString(),Qt::ISODate))return fail("Выдача возможна в период заказа");
                for(auto v:a)if(v.toObject()["carId"]==r["carId"]&&v.toObject()["status"]=="В аренде")return fail("Предыдущая аренда ещё не завершена");
                r["status"]="В аренде";
            }
            else if(action=="Вернуть"&&admin()&&r["status"]=="В аренде") {
                auto date=QDate::fromString(returned,Qt::ISODate);
                if(!date.isValid()||date<QDate::fromString(r["start"].toString(),Qt::ISODate)||date>QDate::currentDate())return fail("Некорректная дата возврата");
                r["status"]="Завершена";
                r["returned"]=returned;
                r["fine"]=double(Fine::calculate(QDate::fromString(r["end"].toString(),Qt::ISODate),date,qint64(find("cars",r["carId"].toString())["rate"].toDouble())));
            }
            else return fail("Операция недоступна");
            a[i]=r;
            auto next=state;
            next["rentals"]=a;
            rentalSubject.notify(r,next);
            return commit(next,"Операция выполнена");
        }
        return fail("Аренда не найдена");
    }
    bool Backend::exportData(QString path) {
        if(!admin())return fail("Нужны права администратора");
        QString e;
        JsonRepository target {
            localPath(path)
        };
        QJsonObject out=state;
        QJsonArray exportedCars=state["cars"].toArray();
        const QString imageDir=QFileInfo(repository.path).absolutePath()+"/images";
        for(int i=0;i<exportedCars.size();++i) {
            auto c=exportedCars[i].toObject();
            const QString image=c["image"].toString();
            if(image.isEmpty()||image.startsWith("qrc:"))continue;
            QFile photo(imageDir+"/"+image);
            if(photo.open(QIODevice::ReadOnly)) {
                c["imageData"]=QString::fromLatin1(photo.readAll().toBase64());
                exportedCars[i]=c;
            }
        }
        out["cars"]=exportedCars;
        if(!target.save(out,&e))return fail(e);
        notice="Данные экспортированы";
        emit changed();
        return true;
    }
    bool Backend::importData(QString path) {
        if(!admin())return fail("Нужны права администратора");
        QString e;
        auto incoming=JsonRepository {
            localPath(path)
        }
        .load(&e);
        if(!e.isEmpty())return fail(e);
        if(incoming["version"]!=1)return fail("Неизвестная версия");
        QSet<QString> users,cars,rentals;
        bool own=false;
        for(QString table: {
            "users","cars","rentals"
        }
        ) {
            if(!incoming[table].isArray())return fail("Отсутствует массив "+table);
            QSet<QString> ids;
            for(auto v:incoming[table].toArray()) {
                auto r=v.toObject();
                auto key=r["id"].toString();
                if(key.isEmpty()||ids.contains(key))return fail("Некорректные идентификаторы");
                ids.insert(key);
            }
            if(table=="users")users=ids;
            if(table=="cars")cars=ids;
        }
        QSet<QString> names,plates;
        for(auto v:incoming["users"].toArray()) {
            auto u=v.toObject();
            QString name=u["name"].toString().toLower();
            if(name.isEmpty()||names.contains(name)||(u["role"]!="admin"&&u["role"]!="client")||u["salt"].toString().isEmpty()||u["hash"].toString().size()!=64)return fail("Некорректный пользователь");
            names.insert(name);
            if(u==current)own=true;
        }
        if(!own)return fail("Импорт должен содержать текущую учётную запись администратора");
        for(auto v:incoming["cars"].toArray()) {
            auto c=v.toObject();
            if(c["brand"].toString().isEmpty()||c["model"].toString().isEmpty()||c["plate"].toString().isEmpty()||plates.contains(c["plate"].toString().toLower())||c["rate"].toInt()<1||c["rate"].toInt()>1000000)return fail("Некорректный автомобиль");
            plates.insert(c["plate"].toString().toLower());
        }
        auto rs=incoming["rentals"].toArray();
        for(int i=0;i<rs.size();++i) {
            auto r=rs[i].toObject();
            auto s=QDate::fromString(r["start"].toString(),Qt::ISODate),end=QDate::fromString(r["end"].toString(),Qt::ISODate);
            if(!users.contains(r["userId"].toString())||!cars.contains(r["carId"].toString())||!s.isValid()||!end.isValid()||s>=end||r["amount"].toDouble(-1)<0||r["fine"].toDouble(-1)<0||!QStringList {
                "Заказ","В аренде","Завершена","Отменена"
            }
            .contains(r["status"].toString()))return fail("Некорректная аренда");
            const Rental candidate = Rental::fromJson(r);
            for(int j=0;j<i;++j) {
                const Rental existing = Rental::fromJson(rs[j].toObject());
                if (candidate.carId != existing.carId) continue;
                if (candidate.status == "В аренде" && existing.status == "В аренде")
                    return fail("У автомобиля несколько незавершённых выдач");
                if (candidate.isLive() && existing.isLive() && existing.overlaps(s, end))
                    return fail("Пересекающиеся аренды");
            }
        }
        {
            QJsonArray importedCars=incoming["cars"].toArray();
            const QString imageDir=QFileInfo(repository.path).absolutePath()+"/images";
            for(int i=0;i<importedCars.size();++i) {
                auto c=importedCars[i].toObject();
                QString image=c["image"].toString();
                const QString data=c["imageData"].toString();
                c.remove("imageData");
                if(!data.isEmpty()) {
                    const QByteArray bytes=QByteArray::fromBase64(data.toLatin1());
                    const QString suffix=QFileInfo(image).suffix().toLower();
                    const bool jpg=bytes.startsWith("\xFF\xD8\xFF");
                    const bool png=bytes.startsWith("\x89PNG");
                    if(bytes.isEmpty()||bytes.size()>5*1024*1024||!((jpg&&(suffix=="jpg"||suffix=="jpeg"))||(png&&suffix=="png")))
                        return fail("Некорректное фото автомобиля в файле импорта");
                    QDir().mkpath(imageDir);
                    const QString name=id()+"."+suffix;
                    QFile photo(imageDir+"/"+name);
                    if(!photo.open(QIODevice::WriteOnly)||photo.write(bytes)!=bytes.size())return fail("Не удалось сохранить фото из импорта");
                    image=name;
                }
                else if(image.startsWith("qrc:")) {
                    if(!defaultPhotos().values().contains(image))image.clear();
                }
                else if(image.contains('/')||image.contains('\\')||image.contains(".."))image.clear();
                c["image"]=image;
                importedCars[i]=c;
            }
            incoming["cars"]=importedCars;
        }
        applyDefaultPhotos(incoming);
        CarStatusObserver::syncAll(incoming);
        return commit(incoming,"Импорт выполнен");
    }
    bool Backend::buildReport(QString from,QString to) {
        if(!admin())return fail("Нужны права администратора");
        const QDate first=QDate::fromString(from,Qt::ISODate),last=QDate::fromString(to,Qt::ISODate);
        if(!first.isValid()||!last.isValid()||last<first)return fail("Укажите корректный период отчёта");
        const QJsonArray rows=ReportManager::carReport(state["cars"].toArray(),state["rentals"].toArray(),first,last);
        reportModel.replace(rows);
        reportSummary=QString("Период %1 — %2   •   Доход: %3 ₽   •   Загрузка парка: %4%").arg(from,to).arg(ReportManager::totalIncome(rows)).arg(ReportManager::totalLoad(rows,int(first.daysTo(last))+1));
        qint64 rentalsCount=0,daysCount=0;
        for(auto v:rows) {
            rentalsCount+=v.toObject()["rentals"].toInt();
            daysCount+=qint64(v.toObject()["days"].toDouble());
        }
        totals= {
            {"income",double(ReportManager::totalIncome(rows))},
            {"load",ReportManager::totalLoad(rows,int(first.daysTo(last))+1)},
            {"rentals",double(rentalsCount)},
            {"days",double(daysCount)},
            {"period",from+" — "+to}
        };
        notice.clear();
        emit changed();
        return true;
    }
