import 'package:flutter_test/flutter_test.dart';
import 'package:universal_1d_barcode_test_app/main.dart';

void main() {
  testWidgets('App renders dashboard title', (WidgetTester tester) async {
    await tester.pumpWidget(const UniversalBarcodeTestApp());
    expect(find.byType(DashboardPage), findsOneWidget);
  });
}
