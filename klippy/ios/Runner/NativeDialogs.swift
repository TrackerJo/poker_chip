import Flutter
import UIKit

enum NativeDialogs {
  static func register(with messenger: FlutterBinaryMessenger) {
    let channel = FlutterMethodChannel(name: "com.kazoom.klippy/dialogs", binaryMessenger: messenger)
    channel.setMethodCallHandler { call, result in
      guard call.method == "confirm" || call.method == "prompt" else {
        result(FlutterMethodNotImplemented)
        return
      }
      let isPrompt = call.method == "prompt"
      guard let presenter = UIApplication.shared.connectedScenes
        .compactMap({ $0 as? UIWindowScene })
        .first(where: { $0.activationState == .foregroundActive })?
        .keyWindow?.rootViewController,
        presenter.presentedViewController == nil
      else {
        result(isPrompt ? nil : false)
        return
      }

      let arguments = call.arguments as? [String: Any] ?? [:]
      let alert = UIAlertController(
        title: arguments["title"] as? String,
        message: isPrompt ? nil : arguments["detail"] as? String,
        preferredStyle: .alert
      )
      alert.overrideUserInterfaceStyle = arguments["dark"] as? Bool == true ? .dark : .light
      alert.addAction(UIAlertAction(title: "Cancel", style: .cancel) { [weak alert] _ in
        finish(alert, with: isPrompt ? nil : false, result: result)
      })

      if isPrompt {
        addInput(to: alert, arguments: arguments, result: result)
      } else {
        let style: UIAlertAction.Style = arguments["destructive"] as? Bool == true ? .destructive : .default
        alert.addAction(UIAlertAction(title: arguments["label"] as? String, style: style) { [weak alert] _ in
          finish(alert, with: true, result: result)
        })
      }
      presenter.present(alert, animated: true)
    }
  }

  private static func addInput(
    to alert: UIAlertController,
    arguments: [String: Any],
    result: @escaping FlutterResult
  ) {
    let secret = arguments["secret"] as? Bool == true
    func input(from field: UITextField?) -> String? {
      guard let text = field?.text else { return nil }
      let value = secret ? text : text.trimmingCharacters(in: .whitespacesAndNewlines)
      return value.isEmpty ? nil : text
    }

    alert.addTextField { field in
      field.isSecureTextEntry = secret
      field.autocorrectionType = secret ? .no : .default
      field.spellCheckingType = secret ? .no : .default
      field.textContentType = secret ? .password : nil
      field.text = arguments["initial"] as? String
      field.placeholder = arguments["hint"] as? String
      field.accessibilityLabel = alert.title
      field.returnKeyType = .done
    }
    let field = alert.textFields?.first
    let done = UIAlertAction(title: "Done", style: .default) { [weak alert, weak field] _ in
      finish(alert, with: input(from: field), result: result)
    }
    done.isEnabled = input(from: field) != nil
    field?.addAction(UIAction { [weak field, weak done] _ in
      done?.isEnabled = input(from: field) != nil
    }, for: .editingChanged)
    field?.addAction(UIAction { [weak alert, weak field] _ in
      guard let value = input(from: field) else { return }
      finish(alert, with: value, result: result)
    }, for: .editingDidEndOnExit)
    alert.addAction(done)
  }

  private static func finish(_ alert: UIAlertController?, with value: Any?, result: @escaping FlutterResult) {
    // A confirmation can open another alert as soon as Dart receives the result.
    if let alert, alert.presentingViewController != nil {
      if alert.isBeingDismissed, let transition = alert.transitionCoordinator,
        transition.animate(alongsideTransition: nil, completion: { _ in result(value) }) {
        return
      }
      alert.dismiss(animated: true) { result(value) }
    } else {
      result(value)
    }
  }
}
