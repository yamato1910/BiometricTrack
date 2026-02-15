// Firebase Configuration
const firebaseConfig = {
  apiKey: "AIzaSyDT93xIPwFDQX6yepdQlKV6oQLj7zHhcbw",
  authDomain: "smart-classroom-45264.firebaseapp.com",
  databaseURL: "https://smart-classroom-45264-default-rtdb.asia-southeast1.firebasedatabase.app",
  projectId: "smart-classroom-45264",
  storageBucket: "smart-classroom-45264.firebasestorage.app",
  messagingSenderId: "289818092703",
  appId: "1:289818092703:web:6d1106f179dff897c9eeaa",
  measurementId: "G-3NVW5LSW9F"
};

// Initialize Firebase
if (typeof firebase !== 'undefined') {
    firebase.initializeApp(firebaseConfig);
    var database = firebase.database();
    console.log('Firebase initialized with Project ID: ' + firebaseConfig.projectId);
} else {
    console.error('Firebase SDK not loaded!');
}
