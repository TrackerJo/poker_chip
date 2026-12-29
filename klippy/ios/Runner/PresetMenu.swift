import Flutter
import UIKit

final class PresetMenuFactory: NSObject, FlutterPlatformViewFactory {
  static let viewType = "com.kazoom.klippy/preset_menu"
  private let messenger: FlutterBinaryMessenger

  init(messenger: FlutterBinaryMessenger) {
    self.messenger = messenger
  }

  func createArgsCodec() -> FlutterMessageCodec & NSObjectProtocol {
    FlutterStandardMessageCodec.sharedInstance()
  }

  func create(
    withFrame frame: CGRect,
    viewIdentifier viewId: Int64,
    arguments args: Any?
  ) -> FlutterPlatformView {
    let channel = FlutterMethodChannel(
      name: "\(Self.viewType)/\(viewId)",
      binaryMessenger: messenger
    )
    return PresetMenuView(frame: frame, arguments: args as? [String: Any] ?? [:], channel: channel)
  }
}

private final class PresetMenuView: NSObject, FlutterPlatformView {
  private let button: UIButton

  init(frame: CGRect, arguments: [String: Any], channel: FlutterMethodChannel) {
    button = UIButton(type: .system)
    super.init()
    button.frame = frame
    button.overrideUserInterfaceStyle = arguments["dark"] as? Bool == true ? .dark : .light
    button.tintColor = .secondaryLabel
    button.accessibilityLabel = arguments["label"] as? String
    button.setImage(UIImage(systemName: "ellipsis", withConfiguration:
      UIImage.SymbolConfiguration(pointSize: 20, weight: .semibold)), for: .normal)

    let symbols = ["edit": "pencil", "moveUp": "arrow.up", "moveDown": "arrow.down", "delete": "trash"]
    let items = arguments["items"] as? [[String: String]] ?? []
    let actions = items.compactMap { item -> UIAction? in
      guard let id = item["id"], let title = item["label"] else { return nil }
      return UIAction(
        title: title,
        image: symbols[id].flatMap { UIImage(systemName: $0) },
        attributes: id == "delete" ? .destructive : []
      ) { _ in
        channel.invokeMethod("select", arguments: id)
      }
    }
    button.menu = UIMenu(children: actions)
    button.showsMenuAsPrimaryAction = true
  }

  func view() -> UIView { button }
}
