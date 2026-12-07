import QtQuick 2.12
import QtQuick.Controls 2.5
import QtQuick.Layouts 1.12
import QtGraphicalEffects 1.12
import QtQuick.Dialogs 1.3 as NativeDialogs
import QtQuick.Controls 1.4 as LegacyControls
ApplicationWindow {
 id: win; visible: true; width: 1180; height: 800; minimumWidth: 900; minimumHeight: 650
 title: "AutoRent — агентство аренды"; color: "#eef2f6"
 property real tabWidth: Math.floor(Math.min(width-48, 1600)/(agency.admin ? 4 : 2))
 property real fs: 1 + (ui-1)*0.35
 property real ui: Math.max(1, Math.min(1.7, width/1200))
 property string selectedCar: ""
 property string selectedTitle: ""
property bool choosingStart: true
property string bookingHint: ""
function parseDate(value) {
    var p = value.split("-")
    return p.length === 3 ? new Date(Number(p[0]), Number(p[1]) - 1, Number(p[2])) : new Date()
}
function statusBg(s) { return s==="Свободен"||s==="Завершена" ? "#c9e8d2" : s==="Заказ" ? "#d6e6f5" : s==="В аренде" ? "#f6d9b8" : "#e3e6ea" }
function statusFg(s) { return s==="Свободен"||s==="Завершена" ? "#1f6a3a" : s==="Заказ" ? "#1f4e79" : s==="В аренде" ? "#8a4b0a" : "#58687a" }
function addDays(base, n) { return new Date(base.getFullYear(), base.getMonth(), base.getDate() + n) }
function syncEnd() {
    var first = parseDate(start.text)
    if (tariff.currentIndex === 1) {
        end.text = Qt.formatDate(addDays(first, weeks.value * 7), "yyyy-MM-dd")
    } else if (!end.text || parseDate(end.text) <= first) {
        end.text = Qt.formatDate(addDays(first, 1), "yyyy-MM-dd")
    }
}
 Timer { id: messageTimer; interval: 4000; onTriggered: agency.clearMessage() }
 Connections { target: agency; onChanged: if(agency.message.length>0) messageTimer.restart() }
 NativeDialogs.FileDialog { id: photoDialog; title: "Фото автомобиля"; nameFilters: ["Изображения (*.jpg *.jpeg *.png)"]; onAccepted: imagePath.text=fileUrl.toString() }
 NativeDialogs.FileDialog { id: transfer; title: selectExisting ? "Импорт данных" : "Экспорт данных"; nameFilters: ["JSON (*.json)"]; onAccepted: selectExisting ? agency.importData(fileUrl.toString()) : agency.exportData(fileUrl.toString()) }
 Dialog { id: confirmImport; title: "Заменить данные агентства?"; modal: true; anchors.centerIn: parent; standardButtons: Dialog.Yes | Dialog.No; onAccepted: { transfer.selectExisting=true; transfer.open() }
 Label { text: "Импорт заменит текущие данные. Сначала экспортируйте резервную копию."; wrapMode: Text.WordWrap; width: 450 } }
 Dialog { id: booking; title: "Заказ · " + selectedTitle; modal: true; anchors.centerIn: parent; standardButtons: Dialog.NoButton
 onAboutToShow: { bookingHint=""; start.text=Qt.formatDate(new Date(),"yyyy-MM-dd"); tariff.currentIndex=0; weeks.value=1; end.text=""; syncEnd() }
 ColumnLayout { spacing: 10
 Label { text: "Выберите даты в календаре. День окончания аренды не оплачивается." }
 ComboBox {
     id: rentalClient
     objectName: "rentalClient"
     visible: agency.admin
     model: agency.clients
     textRole: "name"
     currentIndex: -1
     displayText: currentIndex < 0 ? "Выберите клиента" : currentText
     Layout.fillWidth: true
     Accessible.name: "Клиент для заказа"
 }
 ComboBox { id: tariff; model: ["Посуточный тариф", "Недельный тариф"]; Layout.fillWidth: true; onCurrentIndexChanged: { bookingHint=""; if(start.text) { if(currentIndex===1) end.text=""; syncEnd() } } }
 Label { text: "Недельный тариф: аренда только целыми неделями. За каждые 7 дней оплачивается 6 — седьмой день в подарок."; visible: tariff.currentIndex===1; color: "#58687a"; wrapMode: Text.WordWrap; Layout.maximumWidth: 450 }
 Label { text: "Посуточный тариф: можно выбрать любое количество суток."; visible: tariff.currentIndex===0; color: "#58687a"; wrapMode: Text.WordWrap; Layout.maximumWidth: 450 }
RowLayout { Layout.fillWidth: true
    Label { text: "Начало:"; Layout.preferredWidth: 80 }
    TextField { id: start; objectName: "bookingStart"; text: Qt.formatDate(new Date(), "yyyy-MM-dd"); placeholderText: "Начало"; readOnly: true; Layout.fillWidth: true }
    Button { text: "📅"; Accessible.name: "Выбрать дату начала"; onClicked: { choosingStart=true; calendar.minimumDate=new Date(); calendar.selectedDate=parseDate(start.text); datePicker.open() } }
}
RowLayout { Layout.fillWidth: true; visible: tariff.currentIndex===1
    Label { text: "Недель:"; Layout.preferredWidth: 80 }
    SpinBox { id: weeks; from: 1; to: 52; value: 1; editable: false; onValueChanged: { bookingHint=""; if(tariff.currentIndex===1) syncEnd() } }
    Label { text: "(" + weeks.value*7 + " дн.)"; color: "#58687a" }
}
RowLayout { Layout.fillWidth: true
    Label { text: "Окончание:"; Layout.preferredWidth: 80 }
    TextField { id: end; objectName: "bookingEnd"; placeholderText: "Окончание"; readOnly: true; Layout.fillWidth: true }
    Button { visible: tariff.currentIndex===0; text: "📅"; Accessible.name: "Выбрать дату окончания"; onClicked: { choosingStart=false; var first=parseDate(start.text); calendar.minimumDate=addDays(first,1); calendar.selectedDate=end.text ? parseDate(end.text) : calendar.minimumDate; datePicker.open() } }
}
 Label { text: bookingHint; visible: text.length>0; color: "#8b321a"; wrapMode: Text.WordWrap; Layout.maximumWidth: 450 }
 Label { text: "Стоимость: " + agency.quoteDetails(selectedCar,start.text,end.text,tariff.currentText); wrapMode: Text.WordWrap; Layout.maximumWidth: 450; font.bold: true }
 Label { text: agency.message; color: "#8b321a"; wrapMode: Text.WordWrap; Layout.maximumWidth: 450 }
 RowLayout { Layout.fillWidth: true; Layout.preferredWidth: 460; spacing: 10
     Button {
         objectName: "confirmBooking"
         text: "Подтвердить заказ"
         enabled: agency.quoteDetails(selectedCar,start.text,end.text,tariff.currentText).indexOf("₽")>=0 && (!agency.admin || rentalClient.currentIndex>=0)
         Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignVCenter
         onClicked: {
             var saved = agency.admin
                 ? agency.bookForClient(selectedCar, start.text, end.text, tariff.currentText, agency.clients.idAt(rentalClient.currentIndex))
                 : agency.book(selectedCar, start.text, end.text, tariff.currentText)
             if (saved) booking.close()
         }
     }
     Button { text: "Закрыть"; Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignVCenter; onClicked: booking.close() }
 }
 }
 }
 ColumnLayout { anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.horizontalCenter: parent.horizontalCenter; anchors.topMargin: 24; anchors.bottomMargin: 24; width: Math.min(parent.width-48, 1600); spacing: 16
 RowLayout { Layout.fillWidth: true
 Label { text: "AutoRent"; font.pixelSize: 30; font.bold: true; color: "#143b57" }
 Label { text: "Аренда автомобилей"; color: "#58687a"; Layout.fillWidth: true }
 Label { text: agency.loggedIn ? agency.userName + (agency.admin ? " · Администратор" : " · Клиент") : "Вход в агентство" }
 Button { visible: agency.loggedIn; text: "Выйти"; onClicked: { agency.logout(); password.clear(); username.clear(); tabs.currentIndex=0; search.clear(); dateFilterField.clear(); status.currentIndex=0 } }
 }
 Rectangle { Layout.fillWidth: true; height: 44; color: "#dce9f3"; radius: 6; visible: agency.message.length>0
 Label { anchors.fill: parent; anchors.margins: 10; text: agency.message; elide: Text.ElideRight; color: "#143b57" }
 }
 ColumnLayout { visible: !agency.loggedIn; Layout.alignment: Qt.AlignHCenter; Layout.fillHeight: true
 Label { text: "Добро пожаловать"; font.pixelSize: 26 }
 TextField { id: username; placeholderText: "Имя пользователя"; Layout.preferredWidth: 320 }
 TextField { id: password; placeholderText: "Пароль"; echoMode: TextInput.Password; Layout.preferredWidth: 320; onAccepted: agency.login(username.text,password.text) }
 RowLayout {
 Button { text: "Войти"; onClicked: agency.login(username.text,password.text) }
 Button { text: "Регистрация клиента"; onClicked: agency.registerUser(username.text,password.text) }
 }
 Label { text: "Учебные аккаунты\nadmin / admin123\nclient / client123"; color: "#58687a" }
 Item { Layout.fillHeight: true }
 }
 ColumnLayout { visible: agency.loggedIn; Layout.fillHeight: true; Layout.fillWidth: true
 Label { visible: agency.admin; text: agency.summary; font.pixelSize: 16; Layout.fillWidth: true; wrapMode: Text.WordWrap }
 RowLayout { visible: tabs.currentIndex<2
 TextField { id: search; placeholderText: "Марка, модель или клиент"; Layout.preferredWidth: 300; onTextChanged: agency.filter(text,status.currentText,dateFilterField.text) }
 ComboBox { id: status; model: ["Все","Свободен","В аренде"]; onCurrentTextChanged: agency.filter(search.text,currentText,dateFilterField.text) }
 RowLayout { spacing: 4
     TextField { id: dateFilterField; placeholderText: "Дата аренды"; readOnly: true; Layout.preferredWidth: 140; onTextChanged: agency.filter(search.text,status.currentText,text) }
     Button { text: "📅"; Accessible.name: "Выбрать дату фильтра"; onClicked: { filterCalendar.selectedDate=dateFilterField.text ? parseDate(dateFilterField.text) : new Date(); filterDatePicker.open() } }
 }
 Button { text: "Сбросить"; onClicked: { search.clear(); status.currentIndex=0; dateFilterField.clear() } }
 Item { Layout.fillWidth: true }
 }
 TabBar { id: tabs; Layout.fillWidth: true; onCurrentIndexChanged: if(currentIndex===3 && agency.admin) agency.buildReport(reportFrom.text,reportTo.text)
 TabButton { text: "Автопарк"; width: win.tabWidth } TabButton { text: agency.admin ? "Заказы и аренды" : "Мои аренды"; width: win.tabWidth } TabButton { text: "Управление"; visible: agency.admin; width: visible ? win.tabWidth : 0 } TabButton { text: "Отчёты"; visible: agency.admin; width: visible ? win.tabWidth : 0 }
 }
 StackLayout { currentIndex: tabs.currentIndex; Layout.fillWidth: true; Layout.fillHeight: true
 ListView { clip: true; spacing: 10; model: agency.cars; ScrollBar.vertical: ScrollBar {}
 delegate: Rectangle {
        width: ListView.view.width; height: Math.round(150*win.ui); radius: 10; color: "white"; opacity: 0
        Component.onCompleted: opacity = 1
        Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
 Item { anchors.fill: parent; anchors.margins: 12
 Rectangle { id: photoBox; width: Math.round(220*win.ui); height: parent.height; anchors.left: parent.left; radius: 10; color: "#dce9f3"; clip: true
  Label { anchors.centerIn: parent; text: "Нет фото"; color: "#58687a"; visible: carPhoto.status!==Image.Ready }
  Image { id: carPhoto; anchors.fill: parent; source: record.imageUrl; fillMode: Image.PreserveAspectCrop; asynchronous: true; sourceSize.width: 900
   layer.enabled: true
   layer.effect: OpacityMask { maskSource: Rectangle { width: photoBox.width; height: photoBox.height; radius: 10 } }
  }
 }
 Column { id: rightPanel; width: Math.round(190*win.ui); anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; spacing: 8
  Label { text: record.rate+" ₽ / сутки"; font.pixelSize: Math.round(22*win.fs); font.bold: true; width: parent.width; horizontalAlignment: Text.AlignRight }
  Row { spacing: 8; anchors.right: parent.right
   Button { text: "Заказать"; width: Math.round(90*win.ui); font.pixelSize: Math.round(14*win.fs); onClicked: { selectedCar=record.id;selectedTitle=record.brand+" "+record.model;rentalClient.currentIndex=-1;booking.open() } }
   Button { visible: agency.admin; text: "Удалить"; width: Math.round(90*win.ui); font.pixelSize: Math.round(14*win.fs); onClicked: { deletion.carId=record.id; deletion.open() } }
  }
 }
 Column { anchors.left: photoBox.right; anchors.leftMargin: 18; anchors.right: rightPanel.left; anchors.rightMargin: 16; anchors.verticalCenter: parent.verticalCenter; spacing: 8
  Label { text: record.brand+" "+record.model; font.pixelSize: Math.round(24*win.fs); font.bold: true }
  Rectangle { width: statusText.implicitWidth+Math.round(24*win.ui); height: Math.round(26*win.ui); radius: height/2; color: record.status==="Свободен" ? "#c9e8d2" : "#f6d9b8"
   Label { id: statusText; anchors.centerIn: parent; text: record.status; font.pixelSize: Math.round(13*win.fs); color: record.status==="Свободен" ? "#1f6a3a" : "#8a4b0a" }
  }
  Label { text: "Госномер: "+record.plate; color: "#58687a"; font.pixelSize: Math.round(15*win.fs) }
  Label { text: "Недельный тариф: "+(record.rate*6)+" ₽ за неделю (выгода "+record.rate+" ₽)"; color: "#58687a"; font.pixelSize: Math.round(15*win.fs) }
 }
 }
 }
 Label { visible: parent.count===0; text: "Автомобили по запросу отсутствуют"; anchors.centerIn: parent }
 }
 ListView { clip: true; spacing: 10; model: agency.rentals; ScrollBar.vertical: ScrollBar {}
 delegate: Rectangle {
        id: rentalCard
        property string returnDate: Qt.formatDate(new Date(),"yyyy-MM-dd")
        width: ListView.view.width; height: Math.max(Math.round(140*win.ui), rentalContent.implicitHeight+24); color: "white"; radius: 10; opacity: 0
        Component.onCompleted: opacity = 1
        Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
 Rectangle { id: rentalPhoto; width: Math.round(190*win.ui); anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.margins: 12; radius: 10; color: "#dce9f3"; clip: true
  Label { anchors.centerIn: parent; text: "Нет фото"; color: "#58687a"; visible: rentalImage.status!==Image.Ready }
  Image { id: rentalImage; anchors.fill: parent; source: record.imageUrl; fillMode: Image.PreserveAspectCrop; asynchronous: true; sourceSize.width: 800
   layer.enabled: true
   layer.effect: OpacityMask { maskSource: Rectangle { width: rentalPhoto.width; height: rentalPhoto.height; radius: 10 } }
  }
 }
 ColumnLayout { id: rentalContent; anchors.left: rentalPhoto.right; anchors.leftMargin: 18; anchors.right: parent.right; anchors.rightMargin: 12; anchors.top: parent.top; anchors.topMargin: 12; spacing: 6
 RowLayout { spacing: 12
  Label { text: record.car; font.bold: true; font.pixelSize: Math.round(22*win.fs) }
  Rectangle { width: rentalStatus.implicitWidth+Math.round(24*win.ui); height: Math.round(26*win.ui); radius: height/2; color: win.statusBg(record.status)
   Label { id: rentalStatus; anchors.centerIn: parent; text: record.status; font.pixelSize: Math.round(13*win.fs); color: win.statusFg(record.status) }
  }
 }
 Label { visible: agency.admin; text: "Клиент: "+record.client; color: "#58687a"; font.pixelSize: Math.round(15*win.fs) }
 Label { text: "Период: "+record.start+" → "+record.end+"  ·  "+record.tariff; font.pixelSize: Math.round(15*win.fs) }
 Label { text: "Стоимость: "+record.amount+" ₽"+(record.saving>0 ? " (выгода "+record.saving+" ₽)" : "")+"  ·  Штраф: "+record.fine+" ₽"; font.bold: true; font.pixelSize: Math.round(16*win.fs) }
 RowLayout {
 Button { visible: record.status==="Заказ" && agency.admin; text: "Выдать"; onClicked: agency.transition(record.id,"Выдать","") }
 Button { visible: record.status==="Заказ"; text: "Отменить заказ"; onClicked: agency.transition(record.id,"Отменить","") }
 TextField { id: returned; visible: agency.admin && record.status==="В аренде"; text: rentalCard.returnDate; placeholderText: "Дата возврата"; readOnly: true }
 Button { visible: agency.admin && record.status==="В аренде"; text: "📅"; Accessible.name: "Выбрать дату возврата"; onClicked: { returnDatePicker.card=rentalCard; returnCalendar.minimumDate=parseDate(record.start); returnCalendar.maximumDate=new Date(); returnCalendar.selectedDate=parseDate(rentalCard.returnDate); returnDatePicker.open() } }
 Button { visible: agency.admin && record.status==="В аренде"; text: "Оформить возврат"; onClicked: agency.transition(record.id,"Вернуть",returned.text) }
 }
 }
 }
 Label { visible: parent.count===0; text: "Аренды по запросу отсутствуют"; anchors.centerIn: parent }
 }
 ColumnLayout { enabled: agency.admin
 Label { text: "Добавление автомобиля"; font.pixelSize: 22 }
 RowLayout {
 TextField { id: brand; placeholderText: "Марка" }
 TextField { id: carmodel; placeholderText: "Модель" }
 TextField { id: plate; placeholderText: "Госномер" }
 TextField { id: rate; placeholderText: "Рублей в сутки"; validator: IntValidator { bottom: 1; top: 1000000 } }
 Button { text: "Добавить"; onClicked: if(agency.addCar(brand.text,carmodel.text,plate.text,rate.text,imagePath.text)){brand.clear();carmodel.clear();plate.clear();rate.clear();imagePath.clear()} }
 }
 RowLayout {
 TextField { id: imagePath; placeholderText: "Фото (необязательно, JPG/PNG до 5 МБ)"; readOnly: true; Layout.preferredWidth: 420 }
 Button { text: "Выбрать фото"; onClicked: photoDialog.open() }
 Button { text: "Убрать"; visible: imagePath.text.length>0; onClicked: imagePath.clear() }
 }
 Label { text: "Данные агентства"; font.pixelSize: 22 }
 RowLayout {
 Button { text: "Экспорт JSON"; onClicked: { transfer.selectExisting=false; transfer.open() } }
 Button { text: "Импорт JSON"; onClicked: confirmImport.open() }
 }
 Label { text: "Доход учитывает завершённые аренды и штрафы.\nЗагрузка показывает долю автомобилей, выданных клиентам.\nШтраф за каждый день после срока возврата — двойной суточный тариф." }
 Item { Layout.fillHeight: true }
 }
 ColumnLayout { enabled: agency.admin; spacing: 10
 Label { text: "Отчёт по доходу и загруженности"; font.pixelSize: 22 }
 RowLayout { spacing: 8
 Label { text: "С:" }
 TextField { id: reportFrom; readOnly: true; Layout.preferredWidth: 130; text: Qt.formatDate(new Date(new Date().getFullYear(), new Date().getMonth(), 1),"yyyy-MM-dd") }
 Button { text: "📅"; Accessible.name: "Выбрать начало периода"; onClicked: { reportPicker.pickingFrom=true; reportCalendar.selectedDate=parseDate(reportFrom.text); reportPicker.open() } }
 Label { text: "По:" }
 TextField { id: reportTo; readOnly: true; Layout.preferredWidth: 130; text: Qt.formatDate(new Date(),"yyyy-MM-dd") }
 Button { text: "📅"; Accessible.name: "Выбрать конец периода"; onClicked: { reportPicker.pickingFrom=false; reportCalendar.selectedDate=parseDate(reportTo.text); reportPicker.open() } }
 Button { text: "Сформировать"; onClicked: agency.buildReport(reportFrom.text,reportTo.text) }
 }
 Label { text: agency.reportText; font.bold: true; font.pixelSize: Math.round(16*win.fs); wrapMode: Text.WordWrap; Layout.fillWidth: true }
 ListView { clip: true; spacing: 8; Layout.fillWidth: true; Layout.fillHeight: true; model: agency.report; ScrollBar.vertical: ScrollBar {}
 delegate: Rectangle { width: ListView.view.width; height: Math.round(64*win.ui); radius: 8; color: "white"
  Item { anchors.fill: parent; anchors.margins: 12
   Label { id: incomeLabel; width: Math.round(150*win.ui); horizontalAlignment: Text.AlignRight; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; text: record.income+" ₽"; font.pixelSize: Math.round(18*win.fs) }
   Column { anchors.left: parent.left; anchors.right: incomeLabel.left; anchors.verticalCenter: parent.verticalCenter
    Label { text: record.name+"  ·  "+record.plate; font.bold: true; font.pixelSize: Math.round(17*win.fs) }
    Label { text: "Аренд: "+record.rentals+"  ·  Дней в аренде: "+record.days+"  ·  Загрузка: "+record.load+"%"; color: "#58687a"; font.pixelSize: Math.round(14*win.fs) }
   }
  }
 }
 Label { visible: parent.count===0; text: "Нет данных за период"; anchors.centerIn: parent }
 }
 }
 }
 }
 }
Dialog { id: datePicker; title: choosingStart ? "Дата начала аренды" : "Дата окончания аренды"; modal: true; anchors.centerIn: parent; standardButtons: Dialog.Close
    LegacyControls.Calendar { id: calendar; minimumDate: new Date(); Layout.preferredWidth: 330; Layout.preferredHeight: 280; onClicked: { var value=Qt.formatDate(date,"yyyy-MM-dd"); if(choosingStart) { start.text=value; bookingHint=""; syncEnd(); datePicker.close() } else { end.text=value; bookingHint=""; datePicker.close() } } }
}
Dialog { id: reportPicker; property bool pickingFrom: true; title: pickingFrom ? "Начало периода" : "Конец периода"; modal: true; anchors.centerIn: parent; standardButtons: Dialog.Close
    LegacyControls.Calendar { id: reportCalendar; Layout.preferredWidth: 330; Layout.preferredHeight: 280; onClicked: { var v=Qt.formatDate(date,"yyyy-MM-dd"); if(reportPicker.pickingFrom) reportFrom.text=v; else reportTo.text=v; reportPicker.close(); agency.buildReport(reportFrom.text,reportTo.text) } }
}
Dialog { id: returnDatePicker; property var card: null; title: "Дата возврата автомобиля"; modal: true; anchors.centerIn: parent; standardButtons: Dialog.Close
    LegacyControls.Calendar { id: returnCalendar; Layout.preferredWidth: 330; Layout.preferredHeight: 280; onClicked: { if(returnDatePicker.card) returnDatePicker.card.returnDate=Qt.formatDate(date,"yyyy-MM-dd"); returnDatePicker.close() } }
}
Dialog { id: filterDatePicker; title: "Дата аренды"; modal: true; anchors.centerIn: parent; standardButtons: Dialog.Close
    LegacyControls.Calendar { id: filterCalendar; selectedDate: new Date(); Layout.preferredWidth: 330; Layout.preferredHeight: 280; onClicked: { dateFilterField.text=Qt.formatDate(date,"yyyy-MM-dd"); filterDatePicker.close() } }
}
Dialog { id: deletion; property string carId; title: "Удалить автомобиль из автопарка?"; modal: true; anchors.centerIn: parent; standardButtons: Dialog.Yes | Dialog.No
    Label { text: "Автомобиль будет скрыт из каталога, а история заказов сохранится."; wrapMode: Text.WordWrap; width: 420 }
    onAccepted: agency.removeCar(carId)
}
}

