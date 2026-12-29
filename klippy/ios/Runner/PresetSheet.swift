import Flutter
import SwiftUI
import UIKit

private let nameLimit = 48

final class PresetSheet: NSObject, UISheetPresentationControllerDelegate {
  private weak var host: UIViewController?
  private let result: FlutterResult

  private init(result: @escaping FlutterResult) {
    self.result = result
  }

  static func register(with messenger: FlutterBinaryMessenger) {
    let channel = FlutterMethodChannel(name: "com.kazoom.klippy/preset_sheet", binaryMessenger: messenger)
    channel.setMethodCallHandler { call, result in
      guard call.method == "show" else { return result(FlutterMethodNotImplemented) }
      guard let presenter = UIApplication.shared.connectedScenes
        .compactMap({ $0 as? UIWindowScene })
        .first(where: { $0.activationState == .foregroundActive })?
        .keyWindow?.rootViewController,
        presenter.presentedViewController == nil
      else { return result(false) }

      let arguments = call.arguments as? [String: Any] ?? [:]
      let sheet = PresetSheet(result: result)
      let host = UIHostingController(rootView: PresetForm(
        title: arguments["title"] as? String ?? "New preset",
        channel: channel,
        close: { sheet.close() },
        savingChanged: { sheet.host?.isModalInPresentation = $0 },
        draft: .init(name: arguments["name"] as? String ?? "", url: arguments["url"] as? String ?? "")
      ))
      sheet.host = host
      host.overrideUserInterfaceStyle = arguments["dark"] as? Bool == true ? .dark : .light
      host.modalPresentationStyle = .pageSheet
      if let presentation = host.sheetPresentationController {
        presentation.detents = [.medium(), .large()]
        presentation.prefersGrabberVisible = true
        presentation.prefersScrollingExpandsWhenScrolledToEdge = false
        presentation.prefersEdgeAttachedInCompactHeight = true
        presentation.delegate = sheet
      }
      presenter.present(host, animated: true)
    }
  }

  private func close() {
    host?.dismiss(animated: true) { [result] in result(true) }
  }

  func presentationControllerDidDismiss(_ presentationController: UIPresentationController) {
    result(true)
  }
}

private struct PresetForm: View {
  let title: String
  let channel: FlutterMethodChannel
  let close: () -> Void
  let savingChanged: (Bool) -> Void

  private enum Field: Hashable { case name, url }

  struct Draft: Equatable {
    var name: String
    var url: String
    var arguments: [String: String] { ["name": name, "url": url] }
  }

  @Environment(\.colorScheme) private var colorScheme
  @FocusState private var focusedField: Field?
  @State var draft: Draft
  @State private var validatedDraft: Draft?
  @State private var detail: String?
  @State private var error: String?
  @State private var saving = false

  private var canSave: Bool { validatedDraft == draft && !saving }
  private var accent: Color { color(dark: 0x78bbff, light: 0x0064d8) }
  private var muted: Color { color(dark: 0xb4bac7, light: 0x535e70) }
  private var outline: Color { color(dark: 0x535862, light: 0xa4afbf) }

  var body: some View {
    ScrollView {
      VStack(alignment: .leading, spacing: 18) {
        HStack(spacing: 12) {
          Text(title)
            .font(.title2.bold())
            .accessibilityAddTraits(.isHeader)
          Spacer()
          Button("Cancel", action: close)
            .font(.subheadline.weight(.semibold))
            .frame(minHeight: 44)
            .fixedSize()
        }

        VStack(alignment: .leading, spacing: 7) {
          HStack {
            Text("Name").font(.subheadline.weight(.semibold))
            Spacer()
            Text("\(draft.name.count)/\(nameLimit)")
              .font(.caption.monospacedDigit())
              .foregroundStyle(muted)
              .accessibilityLabel("\(draft.name.count) of \(nameLimit) characters")
          }
          input("Name", placeholder: "Portfolio", text: Binding(
            get: { draft.name },
            set: { draft.name = String($0.prefix(nameLimit)) }
          ), field: .name)
          .textContentType(.name)
          .textInputAutocapitalization(.sentences)
          .submitLabel(.next)
          .onSubmit { focusedField = .url }
        }

        VStack(alignment: .leading, spacing: 7) {
          Text("Link").font(.subheadline.weight(.semibold))
          input("Link", placeholder: "https://example.com", text: $draft.url, field: .url)
            .keyboardType(.URL)
            .textContentType(.URL)
            .textInputAutocapitalization(.never)
            .autocorrectionDisabled()
            .submitLabel(.done)
            .onSubmit { focusedField = nil }
          if let detail {
            Text(detail).font(.footnote).foregroundStyle(muted)
          }
        }

        if let error {
          Text(error).font(.footnote).foregroundStyle(.red)
        }
        Button(action: save) {
          ZStack {
            Text("Save preset").opacity(saving ? 0 : 1)
            if saving { ProgressView().tint(muted) }
          }
          .font(.body.weight(.semibold))
          .padding(.horizontal, 16)
          .padding(.vertical, 12)
          .frame(maxWidth: .infinity, minHeight: 52)
          .foregroundStyle(canSave ? color(dark: 0x08233c, light: 0xffffff) : muted)
          .background(
            canSave ? accent : color(dark: 0x32363f, light: 0xe3e8f0),
            in: RoundedRectangle(cornerRadius: 15)
          )
          .contentShape(RoundedRectangle(cornerRadius: 15))
        }
        .buttonStyle(PresetSaveButtonStyle())
        .accessibilityLabel(saving ? "Saving preset" : "Save preset")
        .disabled(!canSave)
      }
      .disabled(saving)
      .padding(.horizontal, 22)
      .padding(.vertical, 18)
    }
    .background(color(dark: 0x1b1c20, light: 0xf7f8fc))
    .tint(accent)
    .onAppear { validate(draft) }
    .onChange(of: draft, perform: validate)
  }

  private func validate(_ changed: Draft) {
    validatedDraft = nil
    error = nil
    channel.invokeMethod("validate", arguments: changed.arguments) { response in
      guard draft == changed, let validation = response as? [String: Any] else { return }
      validatedDraft = validation["ready"] as? Bool == true ? changed : nil
      detail = validation["detail"] as? String
    }
  }

  private func input(_ title: String, placeholder: String, text: Binding<String>, field: Field) -> some View {
    let shape = RoundedRectangle(cornerRadius: 14)
    let focused = focusedField == field
    return TextField(title, text: text, prompt: Text(placeholder).foregroundColor(muted))
      .font(.body)
      .textFieldStyle(.plain)
      .accessibilityLabel(title)
      .padding(.horizontal, 14)
      .padding(.vertical, 12)
      .frame(minHeight: 52)
      .background {
        shape.fill(color(dark: 0x262830, light: 0xffffff))
          .onTapGesture { focusedField = field }
          .accessibilityHidden(true)
      }
      .overlay {
        shape.strokeBorder(focused ? accent : outline, lineWidth: focused ? 2 : 1)
          .allowsHitTesting(false)
      }
      .focused($focusedField, equals: field)
  }

  private func color(dark: UInt32, light: UInt32) -> Color {
    let rgb = colorScheme == .dark ? dark : light
    return Color(
      red: Double((rgb >> 16) & 255) / 255,
      green: Double((rgb >> 8) & 255) / 255,
      blue: Double(rgb & 255) / 255
    )
  }

  private func save() {
    guard canSave else { return }
    saving = true
    savingChanged(true)
    error = nil
    channel.invokeMethod("save", arguments: draft.arguments) { response in
      if response == nil {
        close()
      } else {
        error = response as? String ?? "Couldn’t save preset."
        saving = false
        savingChanged(false)
      }
    }
  }
}

private struct PresetSaveButtonStyle: ButtonStyle {
  func makeBody(configuration: Configuration) -> some View {
    configuration.label.opacity(configuration.isPressed ? 0.82 : 1)
  }
}
