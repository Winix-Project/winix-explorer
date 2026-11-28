// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

static int checkHostedMenus(QApplication &)
{
    QTemporaryDir directory;
    QFile sourceFile(directory.path()+u"/Fixture.txt"_s);
    fixture(sourceFile);
    const auto url=QUrl::fromLocalFile(directory.path());
    const KFileItem file(QUrl::fromLocalFile(sourceFile.fileName()));
    QWidget host;
    host.resize(600,450);
    const auto result=KPluginFactory::instantiatePlugin<KParts::ReadOnlyPart>(KPluginMetaData(qEnvironmentVariable("WINIX_MENU_PART")),&host);
    auto *part=result.plugin;
    verify(part!=nullptr,u"F2 real WinixExplorerPart loads"_s);
    if (!part) return 1;
    auto *layout=new QVBoxLayout(&host);
    layout->addWidget(part->widget());
    host.show();
    part->openUrl(url);
    verify(QTest::qWaitForWindowExposed(&host),u"F2 host exposed"_s);
    QTest::qWait(500);
    auto *view=qobject_cast<WinixExplorerView *>(part->widget());
    auto *extension=KParts::NavigationExtension::childObject(part);
    verify(view && extension,u"F2 view and navigation extension"_s);
    if (!view || !extension) return 1;
    QPixmap swatch(16,16);
    swatch.fill(QColor("#ff00ff"));
    const QIcon icon(swatch);
    int rootChecks=0,childChecks=0,propertiesTriggered=0,childTriggered=0;
    const auto observe=[&](QMenu &menu,bool child=false,bool hosted=true) {
        const auto originals=menu.actions();
        QList<QString> labels;
        QList<bool> enabled,checked;
        QList<qint64> icons;
        for (auto *action:originals) {
            labels<<action->text();enabled<<action->isEnabled();checked<<action->isChecked();icons<<action->icon().cacheKey();
        }
        const auto inspect=[&, originals, labels, enabled, checked, icons, child, hosted] {
            verify(menu.actions()==originals,u"F2 exact native action identity, order and grouping"_s);
            const auto *review=layoutOf(menu);
            verify(review!=nullptr,u"F2 shared style prepared"_s);
            for (int i=0;i<originals.size();++i) {
                auto *action=originals[i];
                verify(action->text()==labels[i] && action->isEnabled()==enabled[i] && action->isChecked()==checked[i]
                           && action->icon().cacheKey()==icons[i],u"F2 original labels, state and icons unchanged"_s);
                if (hosted && review && !action->isSeparator()) {
                    const auto row=review->rows.value(action);
                    verify(row.suppressIcon && !row.showIcon,
                           u"F2 ordinary native presentation for every host command"_s);
                }
            }
            const auto image=menu.grab().toImage();
            int magenta=0;
            for (int y=0;y<image.height();++y) for (int x=0;x<image.width();++x)
                magenta+=image.pixelColor(x,y).rgb()==QColor("#ff00ff").rgb();
            verify(hosted?magenta==0:magenta>0,hosted?u"F2 application icons suppressed in rendered pixels"_s:u"Other-surface application icon remains visible"_s);
            if (hosted) {if (child) ++childChecks;else ++rootChecks;}
        };
        if (child) QObject::connect(&menu,&QMenu::aboutToShow,&menu,[&menu,inspect] {QTimer::singleShot(0,&menu,inspect);});
        else QTimer::singleShot(0,&menu,inspect);
    };
    auto signal=qOverload<const QPoint &,const KFileItemList &,const KParts::OpenUrlArguments &,
                          KParts::NavigationExtension::PopupFlags,const KParts::NavigationExtension::ActionGroupMap &>(&KParts::NavigationExtension::popupMenu);
    QObject::connect(extension,signal,&host,[&](const QPoint &position,const auto &,const auto &,auto,const auto &groups) {
        QMenu menu(&host);
        auto *openAction=menu.addAction(icon,u"Host Open"_s);
        menu.setDefaultAction(openAction);
        auto *application=menu.addAction(icon,u"Host application root"_s);
        application->setObjectName(u"openwith"_s);
        application->setData(u"host-service"_s);
        menu.addSeparator();
        auto *tools=menu.addMenu(icon,u"Host Tools"_s);
        auto *child=tools->addAction(icon,u"Host application"_s);
        child->setObjectName(u"openwith"_s);
        child->setData(u"child-service"_s);
        QObject::connect(child,&QAction::triggered,&host,[&] {++childTriggered;});
        tools->addSeparator();
        tools->addAction(icon,u"Host child disabled"_s)->setEnabled(false);
        observe(*tools,true);
        auto *toggle=menu.addAction(icon,u"Host checked option"_s);
        toggle->setCheckable(true);toggle->setChecked(true);
        menu.addAction(icon,u"Host disabled option"_s)->setEnabled(false);
        for (const auto &actions:groups) if (!actions.isEmpty()) {menu.addSeparator();menu.addActions(actions);}
        menu.addSeparator();
        auto *properties=menu.addAction(icon,u"Host Properties"_s);
        QObject::connect(properties,&QAction::triggered,&host,[&] {++propertiesTriggered;});
        observe(menu);
        menu.exec(position);
        verify(menu.defaultAction()==openAction,u"F2 host default action preserved"_s);
    });
    const auto request=[&](bool item) {
        Q_EMIT view->requestContextMenu(host.mapToGlobal(QPoint(140,80)),item?file:KFileItem{},item?KFileItemList{file}:KFileItemList{},url);
    };
    open(u"F2-background"_s,[&] {request(false);});
    open(u"F2-item"_s,[&] {request(true);},u"Host Properties"_s);
    verify(propertiesTriggered==1,u"F2 original host callback still fires"_s);
    open(u"F2-tools"_s,[&] {request(false);},u"Host Tools"_s,true,{},true,u"Host application"_s);
    verify(childTriggered==1,u"F2 original submenu callback still fires"_s);
    verify(rootChecks==3 && childChecks==1,u"F2 root and submenu snapshots all inspected"_s);
    QMenu control(&host);
    WinixExplorer::ContextMenu::mark(control,"icon-control");
    auto *application=control.addAction(icon,u"Application icon control"_s);
    application->setObjectName(u"openwith"_s);application->setData(u"control-service"_s);
    open(u"icon-control"_s,[&] {observe(control,false,false);control.exec(host.mapToGlobal(QPoint(160,100)));});
    qInfo()<<"Failures"<<failures.size();
    return failures.isEmpty()?0:1;
}
