// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

// The reviews of a place, from the Mangrove data in the map, like CoMaps Android's review list.
Page {
    Rectangle { anchors.fill:parent; z:-1; color:Style.surface(Theme.colorScheme===Theme.LightOnDark) }
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    id: page

    // MapItem.placePage.
    property QtObject placePage

    SilicaListView {
        anchors.fill: parent
        model: placePage.reviews

        header: Column {
            width: parent.width

            PageHeader {
                title: appInfo.localized("place_reviews_title")
                description: placePage.title
            }
            Row {
                x: Theme.horizontalPageMargin
                spacing: Theme.paddingMedium

                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: placePage.stars.toLocaleString(Qt.locale(), "f", 1)
                    font.pixelSize: Theme.fontSizeLarge
                    color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
                }
                StarRating {
                    anchors.verticalCenter: parent.verticalCenter
                    stars: placePage.stars
                    starSize: Theme.iconSizeSmall
                }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: appInfo.localized("place_reviews", [placePage.reviews.length])
                    color: Theme.secondaryHighlightColor
                }
            }
            SectionHeader {
                text: appInfo.localized("reviews_by_mangrove")
            }
        }

        delegate: ListItem {
            contentHeight: reviewColumn.height + 2 * Theme.paddingMedium
            // A long press copies the review.
            menu: ContextMenu {
                MenuItem {
                    text: appInfo.localized("copy_value", [modelData.opinion])
                    visible: modelData.opinion !== ""
                    onClicked: Clipboard.text = modelData.opinion
                }
            }

            Column {
                id: reviewColumn
                x: Theme.horizontalPageMargin
                y: Theme.paddingMedium
                width: parent.width - 2 * x
                spacing: Theme.paddingSmall

                Item {
                    width: parent.width
                    height: authorLabel.height

                    Label {
                        id: authorLabel
                        anchors {
                            left: parent.left
                            right: dateLabel.left
                            rightMargin: Theme.paddingMedium
                        }
                        text: modelData.author
                        color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
                        truncationMode: TruncationMode.Fade
                    }
                    Label {
                        id: dateLabel
                        anchors {
                            right: parent.right
                            verticalCenter: authorLabel.verticalCenter
                        }
                        text: modelData.date
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.secondaryHighlightColor
                    }
                }
                StarRating {
                    stars: modelData.stars
                }
                Label {
                    width: parent.width
                    visible: text !== ""
                    text: modelData.opinion
                    font.pixelSize: Theme.fontSizeSmall
                    wrapMode: Text.Wrap
                }
            }
        }

        // Writing a review happens on the review site.
        PullDownMenu {
            visible: placePage.reviewApp !== ""
            busy: placePage.resolvingReviewUrl

            MenuItem {
                text: appInfo.localized("add_review", [placePage.reviewApp])
                enabled: !placePage.resolvingReviewUrl
                onClicked: placePage.addReview()
            }
        }

        VerticalScrollDecorator {}
    }
}
