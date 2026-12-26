import SwiftUI
import ServiceManagement

struct SettingsView: View {
    @ObservedObject var model: Controller

    @AppStorage("interfaceLanguage") private var language = "system"

    private var interfaceLocale: Locale {
        let preferred = language == "system" ? (Locale.preferredLanguages.first ?? "en") : language
        let russian = Locale(identifier: preferred).language.languageCode == .russian
        return Locale(identifier: russian ? "ru" : "en")
    }

    private var header: some View {
        HStack {
            Text("Settings").font(.headline)
            Spacer()
            Menu {
                Picker("Language", selection: $language) {
                    Text(verbatim: "System Default").tag("system")
                    Text(verbatim: "English").tag("en")
                    Text(verbatim: "Русский").tag("ru")
                }
                .pickerStyle(.inline)
                .labelsHidden()
            } label: {
                Image(systemName: "globe")
                    .frame(width: 22, height: 22)
            }
            .menuStyle(.borderlessButton)
            .menuIndicator(.hidden)
            .fixedSize()
            .accessibilityLabel("Language")
            .help("Language")
        }
        .padding(.horizontal, 20)
        .padding(.vertical, 12)
    }

    private func warning(_ code: Int32) -> some View {
        HStack(alignment: .top, spacing: 12) {
            Image(systemName: "exclamationmark.triangle.fill")
                .font(.title2).foregroundStyle(.orange).accessibilityHidden(true)
            VStack(alignment: .leading, spacing: 8) {
                if model.needsAccess {
                    Text("Accessibility access required").font(.headline)
                    Text("Swipes are inactive. Allow Swipe to Control in Privacy & Security → Accessibility to filter scrolling and open the panels.")
                } else if code == 4 {
                    Text("Scroll filtering unavailable").font(.headline)
                    Text("Check Accessibility access and reopen the app.")
                } else {
                    Text("Trackpad unavailable").font(.headline)
                    Text("Connect a trackpad and try again. Error \(Int(code)).")
                }
                HStack {
                    if model.needsAccess || code == 4 {
                        Button("Open Accessibility Settings…") {
                            open("com.apple.preference.security?Privacy_Accessibility")
                        }.buttonStyle(.borderedProminent)
                    }
                    Button("Check Again") { model.refresh() }
                }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
        }
        .fixedSize(horizontal: false, vertical: true)
        .padding(14)
        .background(.orange.opacity(0.10), in: RoundedRectangle(cornerRadius: 12))
        .padding(.horizontal, 18)
        .padding(.bottom, 12)
    }

    private func open(_ pane: String) {
        if let url = URL(string: "x-apple.systempreferences:" + pane) {
            NSWorkspace.shared.open(url)
        }
    }

    var body: some View {
        VStack(spacing: 0) {
            header
            if let code = model.problem { warning(code) }
            Divider()
            Form {
                Section("Two-finger swipe") {
                    Picker("Swipe from", selection: $model.edge) {
                        Text("Right").tag(2)
                        Text("Left").tag(1)
                        Text("Both").tag(3)
                    }.pickerStyle(.segmented)
                    Text("Swipe inward from the selected edge to open Control Center.")
                    if model.edge == 2 {
                        Toggle("Move Notification Center to the left edge", isOn: $model.moveNotifications)
                            .toggleStyle(.switch)
                    }
                    if model.edge != 1 && model.notificationConflict {
                        Text("To avoid a conflict on the right edge, turn off Notification Center in Trackpad → More Gestures.")
                        Button("Open Trackpad Settings…") {
                            open("com.apple.Trackpad-Settings.extension")
                        }
                    }
                }
                Section {
                    Toggle(isOn: $model.reduceJump) {
                        HStack(spacing: 7) {
                            Text("Reduce cursor jumps")
                            Text("Beta")
                                .font(.caption.weight(.medium))
                                .foregroundStyle(.secondary)
                                .padding(.horizontal, 6)
                                .padding(.vertical, 2)
                                .background(.quaternary, in: Capsule())
                        }
                    }
                    .toggleStyle(.switch)
                } footer: {
                    Text("May reduce cursor jumps when swiping in from the MacBook case. One-finger movement from the edge may lag or stop responding.")
                }
                Section {
                    Toggle("Launch at login", isOn: Binding(
                        get: { model.login == .enabled || model.login == .requiresApproval },
                        set: model.setLogin))
                    if model.login == .requiresApproval {
                        Button("Approve in Login Items…") { SMAppService.openSystemSettingsLoginItems() }
                    }
                    if let error = model.loginError {
                        Text("Could not update login settings. Error \(error).").foregroundStyle(.red)
                    }
                    Toggle("Show in menu bar", isOn: $model.menu)
                    Toggle("Show in Dock", isOn: $model.dock)
                } footer: {
                    Text("Open Swipe to Control again to return to these settings.")
                }
            }.formStyle(.grouped)
            if let version = Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String {
                Text(verbatim: "v" + version)
                    .font(.caption)
                    .foregroundStyle(.secondary)
                    .frame(maxWidth: .infinity, alignment: .trailing)
                    .padding(.trailing, 20)
                    .padding(.vertical, 6)
            }
            Divider()
            HStack {
                Button("Quit Swipe to Control") { NSApp.terminate(nil) }.keyboardShortcut("q")
                Spacer()
                Button("Done") { NSApp.keyWindow?.close() }.keyboardShortcut(.defaultAction)
            }.padding()
        }
        .frame(width: 490, height: 640)
        .environment(\.locale, interfaceLocale)
    }
}
