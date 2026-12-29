import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';
import 'core/link.dart';
import 'core/loopback.dart';
import 'ui/home.dart';
import 'ui/kit.dart';

Widget feedback(BuildContext context, Widget? child) =>
    AnnotatedRegion<SystemUiOverlayStyle>(
      value: context.dark
          ? SystemUiOverlayStyle.light
          : SystemUiOverlayStyle.dark,
      child: Listener(
        behavior: HitTestBehavior.translucent,
        onPointerDown: (_) => HapticFeedback.selectionClick(),
        child: child,
      ),
    );

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  try {
    final model = Companion(
      await Store.open(),
      kDebugMode && const bool.fromEnvironment('PUCK_SIMULATOR')
          ? Loopback()
          : BluetoothLink(),
    );
    await model.load();
    runApp(Klippy(model));
  } catch (e) {
    runApp(
      MaterialApp(
        builder: feedback,
        home: SheetPage('Klippy', [
          Notice(failure(e)),
          ActionButton('Try again', main),
        ]),
      ),
    );
  }
}

class Klippy extends StatelessWidget {
  const Klippy(this.model, {super.key});
  final Companion model;
  @override
  Widget build(BuildContext context) => Scope(
    model: model,
    child: Builder(
      builder: (context) {
        final theme = context.app.theme;
        return MaterialApp(
          debugShowCheckedModeBanner: false,
          title: 'Klippy',
          theme: brand(Brightness.light),
          darkTheme: brand(Brightness.dark),
          themeMode: theme,
          builder: feedback,
          home: const Home(),
        );
      },
    ),
  );
}
