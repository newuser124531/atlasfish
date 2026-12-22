// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
import app.atlasfish 1.0
import "colors.js" as Colors
import "downloads.js" as Downloads
import "icons.js" as Icons
import "PostcodeLookup.js" as Postcodes

Page {
    palette.primaryColor: Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor: Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)

    id: page

    property SearchModel search
    // The MapItem.
    property QtObject map
    signal resultActivated()
    property bool pickingPersonal: false
    property bool pickingRoute: false
    property string routeTitle: ""
    signal currentLocationPicked()
    signal mapPickRequested()
    property string personalTitle:""
    signal pointPicked(var point)
    readonly property string fullPostcode:Postcodes.normalise(search?search.query:"")
    property var postcodePoint:null
    property var postcodeRequest:null
    property string postcodeMessage:""
    property string lastPostcodeRequest:""
    readonly property bool postcodeBusy:postcodeRequest!==null
    function cancelPostcode() {
        var request=postcodeRequest; postcodeRequest=null; if(postcodeTimeout)postcodeTimeout.stop(); if(request)request.abort()
    }
    function hasExactPostcode() {
        if(!fullPostcode||!search)return false
        for(var i=0;i<resultsView.count;i++){var p=search.pointAt(i);if(p.name&&Postcodes.normalise(p.name)===fullPostcode)return true}
        return false
    }
    function lookupPostcode() {
        var code=fullPostcode,url=Postcodes.endpoint(code)
        if(!appSettings.onlinePostcodes||!url||postcodeBusy||search.minimumStars>0||search.hoursEpoch>=0||page.status!==PageStatus.Active||!Qt.application.active||hasExactPostcode()||lastPostcodeRequest===code)return
        if(search.searching){postcodeDebounce.restart();return}
        lastPostcodeRequest=code
        postcodePoint=null;postcodeMessage=""
        var request=new XMLHttpRequest();postcodeRequest=request
        request.onreadystatechange=function(){
            if(request.readyState!==XMLHttpRequest.DONE||postcodeRequest!==request)return
            postcodeTimeout.stop();postcodeRequest=null
            if(code!==page.fullPostcode)return
            postcodePoint=request.status===200?Postcodes.point(request.responseText,code):null
            postcodeMessage=""
        }
        try{request.open("GET",url);request.send();postcodeTimeout.restart()}catch(e){cancelPostcode();postcodeMessage=""}
    }
    function choosePostcode() {
        if(!postcodePoint)return
        if(pickingPersonal){pointPicked(postcodePoint);pageStack.pop();return}
        if(search.selectPostcode(postcodePoint)){resultActivated();pageStack.pop()}
    }
    Connections { target:appSettings; onChanged:if(!appSettings.onlinePostcodes){page.cancelPostcode();page.postcodePoint=null;postcodeDebounce.stop()} }
    onFullPostcodeChanged:{lastPostcodeRequest="";cancelPostcode();postcodePoint=null;postcodeMessage="";postcodeDebounce.stop();if(fullPostcode)postcodeDebounce.restart()}
    Timer { id:postcodeDebounce; interval:700; onTriggered:page.lookupPostcode() }
    Component.onDestruction:cancelPostcode()
    Timer {id:postcodeTimeout;interval:12000;onTriggered:{page.cancelPostcode();page.postcodeMessage=""}}

    // Rated rows already satisfy the active filter as the worker fills the list.
    readonly property bool canShowMap: !pickingPersonal && resultsView.count > 0 &&
                                       !!search && (!search.searching || search.minimumStars > 0)
    function showOnMap() {
        if (!canShowMap) return
        search.showOnMap()
        pageStack.pop()
    }

    allowedOrientations: Orientation.All
    onStatusChanged: {
        if (status === PageStatus.Active) { if(search.query === "") searchField.forceActiveFocus(); if(fullPostcode&&!postcodePoint&&!postcodeBusy)postcodeDebounce.restart() } else { postcodeDebounce.stop(); cancelPostcode() }
    }

    Rectangle {
        id:searchBar
        x:Theme.horizontalPageMargin; width:parent.width-2*x
        y:page.orientation===Orientation.Portrait?(Screen.topCutout?Screen.topCutout.height:0)+Theme.paddingSmall:Theme.paddingSmall
        height:Theme.itemSizeSmall; radius:height / 2; color:Style.card(Theme.colorScheme===Theme.LightOnDark)
        border.color: searchField.activeFocus ? Style.alpha(Theme.highlightColor, 0.55) : Style.outline(Theme.colorScheme===Theme.LightOnDark)
        border.width: 1
        CmfIcon { id:searchGlyph; name:"search"; width:Theme.iconSizeMedium; anchors.left:parent.left; anchors.leftMargin:Theme.paddingMedium; anchors.verticalCenter:parent.verticalCenter }
        TextInput {
            id:searchField; anchors.left:searchGlyph.right; anchors.leftMargin:Theme.paddingMedium; anchors.right:clearGlyph.left; anchors.rightMargin:Theme.paddingSmall; anchors.verticalCenter:parent.verticalCenter
            text:search.query; font.family:Theme.fontFamily; font.pixelSize:Style.bodySize(); color:Style.ink(Theme.colorScheme===Theme.LightOnDark); selectionColor:Style.accent(Theme.colorScheme===Theme.LightOnDark); clip:true; selectByMouse:true; inputMethodHints:Qt.ImhNoPredictiveText
            onTextChanged:if(search.query!==text)search.query=text
            Keys.onReturnPressed: { if(page.postcodePoint&&resultsView.count===0)page.choosePostcode();else page.showOnMap() }
            Label { anchors.fill:parent; text:page.pickingRoute?page.routeTitle:page.pickingPersonal?appInfo.localized("cmf_ui_29"):appInfo.localized("search"); visible:!searchField.text; color:Style.muted(Theme.colorScheme===Theme.LightOnDark); font.pixelSize:Style.bodySize(); verticalAlignment:Text.AlignVCenter; truncationMode:TruncationMode.Fade }
        }
        Item {
            id:clearGlyph; anchors.right:parent.right; anchors.verticalCenter:parent.verticalCenter; width:Theme.itemSizeMedium; height:parent.height
            CmfIcon { name:"close"; anchors.centerIn:parent; visible:!!searchField.text; width:Theme.iconSizeMedium }
            MouseArea { anchors.fill:parent; enabled:!!searchField.text; Accessible.name:appInfo.localized("cmf_ui_44"); Accessible.role:Accessible.Button; onClicked:{search.query="";searchField.forceActiveFocus()} }
        }
        Connections { target:search; onQueryChanged:if(searchField.text!==search.query)searchField.text=search.query }
    }

    Column {
        id: showMapButton
        anchors.top:searchBar.bottom; anchors.horizontalCenter:parent.horizontalCenter
        width:parent.width-2*Theme.horizontalPageMargin; spacing:Theme.paddingSmall
        TextSwitch {
            width:parent.width
            text:appInfo.localized("cmf_search_saved_labels")
            description:search.hoursEpoch>=0?appInfo.localized("cmf_saved_labels_hours"):""
            automaticCheck:false
            checked:search.includeSavedPlaces
            onClicked:search.includeSavedPlaces=!checked
        }
        Row {
            width:parent.width; spacing:Theme.paddingSmall; visible:page.pickingRoute
            SailNavAction {width:(parent.width-parent.spacing)/2;primary:false;compact:true;text:appInfo.localized("cmf_ui_35");onClicked:page.currentLocationPicked()}
            SailNavAction {width:(parent.width-parent.spacing)/2;primary:false;compact:true;text:appInfo.localized("cmf_ui_36");onClicked:{page.mapPickRequested();pageStack.pop()}}
        }
        Row {
            width:parent.width; spacing:Theme.paddingSmall; visible:!page.pickingPersonal && search.query!==""
            SailNavAction { width:(parent.width-3*parent.spacing-amount.width)/3; compact:true; primary:search.hoursEpoch===0; text:(search.hoursEpoch===0?"✓ ":"")+appInfo.localized("cmf_ui_38"); onClicked:search.hoursEpoch=search.hoursEpoch===0?-1:0 }
            SailNavAction { width:(parent.width-3*parent.spacing-amount.width)/3; compact:true; primary:search.hoursEpoch>0; text:search.hoursEpoch>0?Qt.formatDateTime(new Date(search.hoursEpoch),"ddd hh:mm"):appInfo.localized("cmf_ui_39"); onClicked:{var d=pageStack.push(Qt.resolvedUrl("OpeningFilterPage.qml"),{epoch:search.hoursEpoch});d.accepted.connect(function(){search.hoursEpoch=d.selectedEpoch})} }
            SailNavAction { width:(parent.width-3*parent.spacing-amount.width)/3; compact:true; primary:false; enabled:page.canShowMap; text:appInfo.localized("cmf_ui_96"); onClicked:page.showOnMap() }
            RatingFilter {
                id: amount
                sourceModel: search
                width: Math.max(Theme.itemSizeSmall, parent.width * 0.18)
                overMap: false
            }
        }
        BackgroundItem { width:parent.width; height:Theme.itemSizeMedium; visible:!!page.postcodePoint&&search.minimumStars===0&&search.hoursEpoch<0&&!page.hasExactPostcode(); onClicked:page.choosePostcode()
            CmfIcon { id:postcodeIcon; name:"location"; anchors.left:parent.left; anchors.leftMargin:Theme.paddingSmall; anchors.verticalCenter:parent.verticalCenter }
            Column { anchors.left:postcodeIcon.right; anchors.leftMargin:Theme.paddingMedium; anchors.right:parent.right; anchors.verticalCenter:parent.verticalCenter
                Label { width:parent.width; text:page.postcodePoint?page.postcodePoint.name:""; font.weight:Font.DemiBold; color:Style.ink(Theme.colorScheme===Theme.LightOnDark) }
                Label { width:parent.width; text:appInfo.localized("cmf_ui_43"); font.pixelSize:Style.detailSize(); color:Style.muted(Theme.colorScheme===Theme.LightOnDark) }
            }
        }
    }

    SilicaListView {
        id: categoriesView
        anchors {
            top: showMapButton.visible ? showMapButton.bottom : searchBar.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        clip: true
        visible: search.query === ""
        model: search.categories()

        header: Column {
            width: categoriesView.width

            Column {
                readonly property var country: downloads.positionMap

                width: parent.width
                visible: downloads.noMaps
                spacing: Theme.paddingMedium
                bottomPadding: Theme.paddingLarge

                PageLabel {
                    text: appInfo.localized("search_without_internet_advertisement")
                    color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
                }
                PageLabel {
                    visible: !parent.country.countryId
                    text: appInfo.localized("unknown_current_position")
                    font.pixelSize: Style.detailSize()
                    color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
                }
                PositionMapButtons {
                    width: parent.width
                    country: parent.country
                    onDownloadClicked: Downloads.start(pageStack, function() { page.map.downloadMap(countryId) })
                }
            }

            SectionHeader {
                text: appInfo.localized("history")
                visible: historyRepeater.count > 0
            }
            Repeater {
                id: historyRepeater
                model: appSettings.searchHistory ? search.history : []

                MenuRow {
                    icon: "image://theme/icon-m-history"
                    text: modelData
                    onClicked: search.query = modelData
                }
            }
            MenuRow {
                visible: historyRepeater.count > 0
                icon: "image://theme/icon-m-cancel"
                text: appInfo.localized("clear_search")
                onClicked: Remorse.popupAction(page, appInfo.localized("clear_search"),
                                               function() { search.clearHistory() })
            }
            SectionHeader {
                text: appInfo.localized("categories")
            }
        }

        delegate: MenuRow {
            icon: modelData.key.indexOf("cmf_")===0?Icons.category("category_eat", Theme.colorScheme === Theme.LightOnDark):Icons.category(modelData.key, Theme.colorScheme === Theme.LightOnDark)
            monochrome: false
            text: modelData.key==="cmf_restaurant"?appInfo.localized("cmf_ui_53"):modelData.key==="cmf_cafe"?appInfo.localized("cmf_ui_54"):modelData.key==="cmf_bar"?appInfo.localized("cmf_ui_55"):modelData.key==="cmf_pub"?appInfo.localized("cmf_ui_56"):modelData.name
            onClicked: {
                search.searchCategory(modelData.name)
                page.showOnMap()
            }
        }

        VerticalScrollDecorator {}
    }

    SilicaListView {
        id: resultsView
        anchors.fill: categoriesView
        clip: true
        visible: !categoriesView.visible
        model: search

        PullDownMenu {
            visible: !page.pickingPersonal && resultsView.count > 0

            MenuItem {
                text: appInfo.localized("search_show_on_map")
                onClicked: page.showOnMap()
            }
        }

        delegate: ListItem {
            contentHeight: column.height + 2 * Theme.paddingMedium
            onClicked: {
                if(page.pickingPersonal&&!model.suggest){
                    var point=search.pointAt(index)
                    if(point.lat!==undefined){page.pointPicked(point);pageStack.pop()}
                    return
                }
                if (search.activate(index)) {
                    page.resultActivated()
                    pageStack.pop()
                }
            }

            Column {
                id: column
                x: Theme.horizontalPageMargin
                y: Theme.paddingMedium
                width: parent.width - 2 * x

                Row {
                    width: parent.width
                    spacing: Theme.paddingSmall

                    Icon {
                        id: suggestIcon
                        visible: model.suggest || model.savedPlace
                        anchors.verticalCenter: parent.verticalCenter
                        width: Theme.iconSizeMedium
                        height: width
                        sourceSize: Qt.size(width, height)
                        source: model.savedPlace?"image://theme/icon-m-favorite":"image://theme/icon-m-search"
                    }
                    Label {
                        width: parent.width - (suggestIcon.visible ? suggestIcon.width + parent.spacing : 0)
                        text: model.name
                        textFormat: Text.StyledText
                        font.pixelSize: Style.bodySize()
                        truncationMode: TruncationMode.Fade
                        font.italic: model.suggest
                    }
                }
                ResultLine {
                    text: (model.ratingLabel ? model.ratingLabel + "  " : "") + model.description
                    textFormat: Text.PlainText
                    trailingText: model.openStatus
                    trailingColor: model.openState === SearchModel.Open ? Colors.open
                                 : model.openState === SearchModel.ClosingSoon ? Colors.closingSoon : Colors.closed
                }
                ResultLine {
                    text: model.address
                    textFormat: Text.StyledText
                    trailingText: model.distance
                    trailingColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)
                }
            }
        }

        ViewPlaceholder {
            enabled: resultsView.count === 0 && !search.searching
            text: appInfo.localized("search_not_found")
            hintText: search.hoursEpoch>=0?"Try another opening time":appInfo.localized("search_not_found_query")
        }

        VerticalScrollDecorator {}
    }

    BusyIndicator {
        anchors.centerIn: resultsView
        size: BusyIndicatorSize.Large
        running: search.searching && resultsView.count === 0
    }
}
